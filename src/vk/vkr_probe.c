/*
 * What graphics card the game will render on and how fast it is, before the
 * renderer is made: src/auto_quality.c picks the default settings by it.
 *
 * The speed is measured, since Vulkan has no number for it and "integrated"
 * runs from a tenth of a GTX 1050 to several times one: a 1920x1080 picture
 * copied with filtering (reads and writes of the card's memory, all its
 * texture and pixel units), PROBE_COPIES at a time, until the card has come
 * out of its idle clocks. VKR_PROBE_MS at most, and only for the cards
 * auto_quality.c is not sure of.
 */
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif
#include "vkr.h"

#define PROBE_W 1920u
#define PROBE_H 1080u
#define PROBE_COPIES 8

static double now_ms(void)
{
#ifdef _WIN32
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e3 / (double)f.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
#endif
}

/* A discrete GPU first, then an integrated one, then whatever there is
 * (llvmpipe). The first real GPU listed used to win: on a laptop with both
 * that can be the integrated chip. RECOMP_VK_DEVICE=<n> picks the n-th
 * listed (0-based); say: each one is logged when there are several. */
VkPhysicalDevice vkr_pick_device(VkInstance inst, int say)
{
    VkPhysicalDevice devs[8], got;
    uint32_t n = 8, i;
    const char *want = getenv("RECOMP_VK_DEVICE");
    int best = 0, pick = want && *want ? atoi(want) : -1;
    if (vkEnumeratePhysicalDevices(inst, &n, devs) < 0 || !n)
        return VK_NULL_HANDLE;
    got = devs[0];
    for (i = 0; i < n; i++) {
        VkPhysicalDeviceProperties p;
        int rank;
        vkGetPhysicalDeviceProperties(devs[i], &p);
        rank = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2
             : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
        if (n > 1 && say)
            fprintf(stderr, "[VKR] graphics device %u of %u: %s (%s)\n", i, n, p.deviceName,
                    rank == 2 ? "discrete" : rank == 1 ? "integrated" : "other");
        if ((int)i == pick)
            rank = 3;
        if (rank > best) {
            best = rank;
            got = devs[i];
        }
    }
    return got;
}

typedef struct {
    VkDevice dev;
    VkImage img[2];
    VkDeviceMemory mem[2];
    VkCommandPool pool;
    VkFence fence;
    VkQueryPool qp;
} Probe;

static void to_general(VkCommandBuffer cmd, VkImage img, VkImageLayout from)
{
    VkImageMemoryBarrier b = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask = from ? VK_ACCESS_TRANSFER_WRITE_BIT : 0;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT;
    b.oldLayout = from; b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img;
    b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b.subresourceRange.levelCount = b.subresourceRange.layerCount = 1;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                         0, NULL, 0, NULL, 1, &b);
}

static int probe_image(Probe *pr, const VkPhysicalDeviceMemoryProperties *mp, int k)
{
    VkImageCreateInfo ii = {VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    VkMemoryAllocateInfo ai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    VkMemoryRequirements mr;
    uint32_t i;
    ii.imageType = VK_IMAGE_TYPE_2D; ii.format = VK_FORMAT_B8G8R8A8_UNORM;
    ii.extent.width = PROBE_W; ii.extent.height = PROBE_H; ii.extent.depth = 1;
    ii.mipLevels = ii.arrayLayers = 1; ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (vkCreateImage(pr->dev, &ii, NULL, &pr->img[k]) != VK_SUCCESS)
        return 0;
    vkGetImageMemoryRequirements(pr->dev, pr->img[k], &mr);
    for (i = 0; i < mp->memoryTypeCount; i++)
        if ((mr.memoryTypeBits & (1u << i))
            && (mp->memoryTypes[i].propertyFlags & VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT))
            break;
    if (i == mp->memoryTypeCount)
        return 0;
    ai.allocationSize = mr.size; ai.memoryTypeIndex = i;
    return vkAllocateMemory(pr->dev, &ai, NULL, &pr->mem[k]) == VK_SUCCESS
           && vkBindImageMemory(pr->dev, pr->img[k], pr->mem[k], 0) == VK_SUCCESS;
}

/* ms for one 1920x1080 copy, 0 = could not measure */
static double probe_speed(VkPhysicalDevice phys, const VkPhysicalDeviceMemoryProperties *mp, double max_ms, int say)
{
    Probe pr = {0};
    VkQueueFamilyProperties qp[16];
    uint32_t nq = 16, qf, k;
    float prio = 1.0f;
    VkPhysicalDeviceProperties pp;
    VkDeviceQueueCreateInfo qi = {VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
    VkDeviceCreateInfo di = {VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
    VkCommandPoolCreateInfo pci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    VkCommandBufferAllocateInfo cai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    VkFenceCreateInfo fi = {VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkQueryPoolCreateInfo qpi = {VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
    VkCommandBuffer cmd;
    VkQueue q;
    double best = 0, t0;
    int run;
    vkGetPhysicalDeviceProperties(phys, &pp);
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &nq, qp);
    for (qf = 0; qf < nq && !(qp[qf].queueFlags & VK_QUEUE_GRAPHICS_BIT); qf++)
        ;
    if (qf == nq || !qp[qf].timestampValidBits || pp.limits.timestampPeriod <= 0)
        return 0;
    qi.queueFamilyIndex = qf; qi.queueCount = 1; qi.pQueuePriorities = &prio;
    di.queueCreateInfoCount = 1; di.pQueueCreateInfos = &qi;
    if (vkCreateDevice(phys, &di, NULL, &pr.dev) != VK_SUCCESS)
        return 0;
    vkGetDeviceQueue(pr.dev, qf, 0, &q);
    pci.queueFamilyIndex = qf;
    pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    qpi.queryType = VK_QUERY_TYPE_TIMESTAMP; qpi.queryCount = 2;
    if (!probe_image(&pr, mp, 0) || !probe_image(&pr, mp, 1)
        || vkCreateCommandPool(pr.dev, &pci, NULL, &pr.pool) != VK_SUCCESS
        || vkCreateFence(pr.dev, &fi, NULL, &pr.fence) != VK_SUCCESS
        || vkCreateQueryPool(pr.dev, &qpi, NULL, &pr.qp) != VK_SUCCESS)
        goto out;
    cai.commandPool = pr.pool; cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; cai.commandBufferCount = 1;
    if (vkAllocateCommandBuffers(pr.dev, &cai, &cmd) != VK_SUCCESS)
        goto out;
    t0 = now_ms();
    for (run = 0; run < 3 || now_ms() - t0 < max_ms; run++) {
        VkCommandBufferBeginInfo bi = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        VkSubmitInfo si = {VK_STRUCTURE_TYPE_SUBMIT_INFO};
        VkImageBlit bl = {0};
        uint64_t ts[2];
        double ms;
        bl.srcSubresource.aspectMask = bl.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        bl.srcSubresource.layerCount = bl.dstSubresource.layerCount = 1;
        bl.srcOffsets[1].x = PROBE_W - 8; bl.srcOffsets[1].y = PROBE_H - 8; bl.srcOffsets[1].z = 1;
        bl.dstOffsets[1].x = PROBE_W; bl.dstOffsets[1].y = PROBE_H; bl.dstOffsets[1].z = 1;
        vkResetCommandBuffer(cmd, 0);
        if (vkBeginCommandBuffer(cmd, &bi) != VK_SUCCESS)
            break;
        vkCmdResetQueryPool(cmd, pr.qp, 0, 2);
        for (k = 0; k < 2; k++)
            to_general(cmd, pr.img[k], run ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_UNDEFINED);
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pr.qp, 0);
        for (k = 0; k < PROBE_COPIES; k++) {
            vkCmdBlitImage(cmd, pr.img[k & 1], VK_IMAGE_LAYOUT_GENERAL, pr.img[~k & 1], VK_IMAGE_LAYOUT_GENERAL,
                           1, &bl, VK_FILTER_LINEAR);
            to_general(cmd, pr.img[~k & 1], VK_IMAGE_LAYOUT_GENERAL);
        }
        vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, pr.qp, 1);
        si.commandBufferCount = 1; si.pCommandBuffers = &cmd;
        if (vkEndCommandBuffer(cmd) != VK_SUCCESS || vkQueueSubmit(q, 1, &si, pr.fence) != VK_SUCCESS
            || vkWaitForFences(pr.dev, 1, &pr.fence, VK_TRUE, 2000000000ull) != VK_SUCCESS
            || vkResetFences(pr.dev, 1, &pr.fence) != VK_SUCCESS
            || vkGetQueryPoolResults(pr.dev, pr.qp, 0, 2, sizeof ts, ts, 8, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS)
            break;
        ms = (double)(ts[1] - ts[0]) * pp.limits.timestampPeriod / 1e6 / PROBE_COPIES;
        if (say)
            fprintf(stderr, "[PROBE] %.1f ms: %.4f ms a copy\n", now_ms() - t0, ms);
        if (best <= 0 || ms < best)
            best = ms;
    }
out:
    vkDeviceWaitIdle(pr.dev);
    if (pr.qp) vkDestroyQueryPool(pr.dev, pr.qp, NULL);
    if (pr.fence) vkDestroyFence(pr.dev, pr.fence, NULL);
    if (pr.pool) vkDestroyCommandPool(pr.dev, pr.pool, NULL);
    for (k = 0; k < 2; k++) {
        if (pr.img[k]) vkDestroyImage(pr.dev, pr.img[k], NULL);
        if (pr.mem[k]) vkFreeMemory(pr.dev, pr.mem[k], NULL);
    }
    vkDestroyDevice(pr.dev, NULL);
    return best;
}

int vkr_probe(VkrProbe *out, double max_ms, int say)
{
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO};
    VkInstanceCreateInfo ii = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
    VkInstance inst;
    VkPhysicalDevice phys;
    VkPhysicalDeviceProperties p;
    VkPhysicalDeviceMemoryProperties mp;
    uint32_t i;
    memset(out, 0, sizeof *out);
    app.apiVersion = VK_API_VERSION_1_4;
    ii.pApplicationInfo = &app;
    if (vkCreateInstance(&ii, NULL, &inst) != VK_SUCCESS)
        return 0;
    if ((phys = vkr_pick_device(inst, 0)) == VK_NULL_HANDLE) {
        vkDestroyInstance(inst, NULL);
        return 0;
    }
    vkGetPhysicalDeviceProperties(phys, &p);
    vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    snprintf(out->name, sizeof out->name, "%s", p.deviceName);
    out->discrete = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU;
    out->integrated = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
    for (i = 0; i < mp.memoryHeapCount; i++)
        if ((mp.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
            && mp.memoryHeaps[i].size >> 20 > out->mem_mb)
            out->mem_mb = (uint32_t)(mp.memoryHeaps[i].size >> 20);
    if (max_ms > 0)
        out->copy_ms = probe_speed(phys, &mp, max_ms, say);
    vkDestroyInstance(inst, NULL);
    return 1;
}
