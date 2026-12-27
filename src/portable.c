/*
 * portable.c - keep the emulated hard disk and the saves beside the program
 * (issue #34), for a player who makes a folder named "portable" there.
 *
 * Opt-in on purpose. Without the folder everything stays where the toolkit
 * puts it (kernel_path.c: %LOCALAPPDATA%\xboxrecomp, on Linux
 * $XDG_DATA_HOME/xboxrecomp), which every version of the program finds. Saves
 * beside the program do not follow a player who unzips the next version into
 * a new folder: he would see the old place's saves, without what he played
 * since.
 *
 * The first start with the folder copies the saves he had, once
 * (portable/imported.txt): never moved, never over a save that is already
 * there. The disk images and caches are not copied; the game makes new ones.
 */
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#else
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#include "log.h"

#define TITLE_ID   "4541003c"       /* both discs; xboxrecomp\ is shared by every recompiled game */
#define ROOT_MAX   (260 - 96)       /* room for UDATA\<title>\<save>\<file> in the toolkit's MAX_PATH */

/* ---- paths: UTF-16 on Windows, bytes elsewhere ----------------------------- */

#ifdef _WIN32
typedef WCHAR pchar;
#define P_(s)  L##s
#define P(s)   P_(s)            /* expands a macro (TITLE_ID) first */
#define PATHS  MAX_PATH
#define SEP    L'\\'
#define plen   wcslen
#else
typedef char pchar;
#define P(s)   s
#define PATHS  1024
#define SEP    '/'
#define plen   strlen
#endif

/* out = a/b; 0 when it does not fit (out may be a) */
static int join(pchar *out, const pchar *a, const pchar *b)
{
    size_t na = plen(a), nb = plen(b);
    if (na + nb + 2 > PATHS)
        return 0;
    memmove(out, a, na * sizeof *a);
    out[na] = SEP;
    memcpy(out + na + 1, b, (nb + 1) * sizeof *b);
    return 1;
}

/* For the log and the toolkit: UTF-8. */
static const char *utf8(const pchar *p, char *buf, size_t n)
{
#ifdef _WIN32
    if (!WideCharToMultiByte(CP_UTF8, 0, p, -1, buf, (int)n, NULL, NULL))
        buf[0] = 0;
#else
    snprintf(buf, n, "%s", p);
#endif
    return buf;
}

static int is_dir(const pchar *p)
{
#ifdef _WIN32
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
#else
    struct stat st;
    return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
#endif
}

static int exists(const pchar *p)
{
#ifdef _WIN32
    return GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES;
#else
    return access(p, F_OK) == 0;
#endif
}

static int make_dir(const pchar *p)
{
#ifdef _WIN32
    CreateDirectoryW(p, NULL);
#else
    mkdir(p, 0755);
#endif
    return is_dir(p);
}

static int rename_dir(const pchar *from, const pchar *to)
{
#ifdef _WIN32
    return MoveFileW(from, to) != 0;
#else
    return rename(from, to) == 0;
#endif
}

/* Copies one file, with its time, and has it on the disk before returning. */
static int copy_file(const pchar *from, const pchar *to)
{
#ifdef _WIN32
    HANDLE h;
    int ok;
    if (!CopyFileW(from, to, FALSE))
        return 0;
    SetFileAttributesW(to, FILE_ATTRIBUTE_NORMAL);
    h = CreateFileW(to, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    ok = h != INVALID_HANDLE_VALUE && FlushFileBuffers(h);
    if (h != INVALID_HANDLE_VALUE)
        CloseHandle(h);
    return ok;
#else
    char buf[16384];
    ssize_t n = -1;
    struct stat st;
    int ok = 0, in = open(from, O_RDONLY), out = -1;
    if (in < 0)
        return 0;
    if (fstat(in, &st) == 0 && (out = open(to, O_WRONLY | O_CREAT | O_TRUNC, 0644)) >= 0) {
        while ((n = read(in, buf, sizeof buf)) > 0)
            if (write(out, buf, (size_t)n) != n) {
                n = -1;
                break;
            }
        ok = n == 0 && fsync(out) == 0;
#ifdef __APPLE__
        {
            struct timespec t[2] = { st.st_atimespec, st.st_mtimespec };
            futimens(out, t);
        }
#else
        {
            struct timespec t[2] = { st.st_atim, st.st_mtim };
            futimens(out, t);
        }
#endif
        if (close(out) != 0)
            ok = 0;
    }
    close(in);
    return ok;
#endif
}

/* Copies a folder (from != NULL), or deletes one (from == NULL: `to`). */
static int walk(const pchar *from, const pchar *to, int depth)
{
    const pchar *dir = from ? from : to;
    pchar a[PATHS], b[PATHS];
    int ok = 1;
#ifdef _WIN32
    WIN32_FIND_DATAW fd;
    HANDLE h;
#else
    struct dirent *fd;
    DIR *h;
#endif
    if (depth > 8 || (from && !make_dir(to)))
        return 0;
#ifdef _WIN32
    if (!join(a, dir, L"*") || (h = FindFirstFileW(a, &fd)) == INVALID_HANDLE_VALUE)
        return 0;
    do {
        const pchar *name = fd.cFileName;
        int sub = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    if ((h = opendir(dir)) == NULL)
        return 0;
    while (ok && (errno = 0, fd = readdir(h)) != NULL) {
        const pchar *name = fd->d_name;
        int sub;
#endif
        if (name[0] == '.' && (!name[1] || (name[1] == '.' && !name[2])))
            continue;
        if (!join(a, dir, name) || !join(b, to, name)) {
            ok = 0;
            break;
        }
#ifndef _WIN32
        sub = is_dir(a);
#endif
        if (sub)
            ok = walk(from ? a : NULL, b, depth + 1);
        else if (from)
            ok = copy_file(a, b);
        else
#ifdef _WIN32
            ok = DeleteFileW(b) != 0;
    } while (ok && FindNextFileW(h, &fd));
    if (ok && GetLastError() != ERROR_NO_MORE_FILES)
        ok = 0;
    FindClose(h);
    if (!from)
        RemoveDirectoryW(to);
#else
            ok = unlink(b) == 0;
    }
    if (!fd && errno)
        ok = 0;
    closedir(h);
    if (!from)
        rmdir(to);
#endif
    return ok;
}

/* ---- the places ------------------------------------------------------------- */

/* The "portable" folder beside the program; beside its bin/ for the Linux
 * folder of tools/portable, which replaces bin/ when it is made again. */
static int portable_path(pchar *out)
{
    pchar exe[PATHS], *slash = NULL, *p;
#ifdef _WIN32
    DWORD n = GetModuleFileNameW(NULL, exe, PATHS);
    if (!n || n >= PATHS)
        return 0;
#elif defined(__linux__)
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n <= 0)
        return 0;
    exe[n] = 0;
#else
    return 0;       /* macOS: the launcher has its own data folder */
#endif
    for (p = exe; *p; p++)
        if (*p == SEP)
            slash = p;
    if (!slash)
        return 0;
    *slash = 0;
#ifndef _WIN32
    if ((slash = strrchr(exe, '/')) != NULL && slash != exe && !strcmp(slash, "/bin"))
        *slash = 0;
#endif
    return join(out, exe, P("portable"));
}

/* The toolkit's own place: the same rule as xbox_path_init. */
static int default_system_dir(pchar *out)
{
#ifdef _WIN32
    WCHAR base[MAX_PATH];
    return SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, base)) && join(out, base, L"xboxrecomp");
#else
    const char *xdg = getenv("XDG_DATA_HOME"), *home = getenv("HOME");
    if (xdg && *xdg)
        return join(out, xdg, "xboxrecomp");
    return join(out, home && *home ? home : ".", ".local/share/xboxrecomp");
#endif
}

/* 1 when the player made the folder and it can be written. Silent: the first
 * caller is the one that opens the log. *why: what is wrong with it, or NULL. */
static int usable(const char **why)
{
    static int s_use = -1;
    static const char *s_why;
    pchar dir[PATHS], probe[PATHS], leaf[40];
    if (s_use < 0) {
        s_use = 0;
        if (portable_path(dir) && is_dir(dir)) {
#ifdef _WIN32
            HANDLE h = INVALID_HANDLE_VALUE;
            swprintf_s(leaf, 40, L"write-test-%lu", GetCurrentProcessId());
            if (join(probe, dir, leaf))
                h = CreateFileW(probe, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, NULL);
            if ((s_use = h != INVALID_HANDLE_VALUE) != 0)
                CloseHandle(h);
#else
            int fd = -1;
            snprintf(leaf, sizeof leaf, "write-test-%ld", (long)getpid());
            if (join(probe, dir, leaf))
                fd = open(probe, O_WRONLY | O_CREAT, 0644);
            if ((s_use = fd >= 0) != 0) {
                close(fd);
                unlink(probe);
            }
#endif
            if (!s_use)
                s_why = "it cannot be written";
            else if (plen(dir) > ROOT_MAX) {
                s_use = 0;
                s_why = "its path is too long";
            }
        }
    }
    if (why)
        *why = s_why;
    return s_use;
}

int ssx3_PortableUsable(void)
{
    return usable(NULL);
}

/* Copies one tree (UDATA or TDATA) of this game into `dir`, from the first
 * place that has it: the normal one, else the game folder (versions up to
 * v0.2.8), the order in which the game itself looks. Copied under another
 * name and then renamed, so one that was cut short is never taken for the
 * saves. 0 = there is something and it could not be copied. */
static int import_tree(const pchar *dir, const pchar *game_dir, const pchar *tree)
{
    pchar from[PATHS], to[PATHS], part[PATHS], leaf[40];
    char a[600], b[600];
    int i;
    if (!join(to, dir, tree) || !join(to, to, P(TITLE_ID)))
        return 0;
    if (is_dir(to)) {
        log_msg(LOG_INFO, "SAVE", "%s has saves already: none are copied into it", utf8(to, b, sizeof b));
        return 1;
    }
    for (i = 0; i < 2; i++) {
        if (i ? !join(from, game_dir, tree) : (!default_system_dir(from) || !join(from, from, tree)))
            continue;
        if (join(from, from, P(TITLE_ID)) && is_dir(from))
            break;
    }
    if (i == 2)
        return 1;
#ifdef _WIN32
    swprintf_s(leaf, 40, L"copying-%lu", GetCurrentProcessId());
#else
    snprintf(leaf, sizeof leaf, "copying-%ld", (long)getpid());
#endif
    if (!join(part, dir, leaf))
        return 0;
    if (is_dir(part))
        walk(NULL, part, 0);
    if (walk(from, part, 0) && join(to, dir, tree) && make_dir(to)
            && join(to, to, P(TITLE_ID)) && rename_dir(part, to)) {
        log_msg(LOG_INFO, "SAVE", "first start with the portable folder: saves copied from %s to %s (the old ones stay)",
                utf8(from, a, sizeof a), utf8(to, b, sizeof b));
        return 1;
    }
    walk(NULL, part, 0);
    if (is_dir(to))         /* a second game started at the same time did it */
        return 1;
    log_msg(LOG_ERROR, "SAVE", "the saves in %s could not be copied to %s", utf8(from, a, sizeof a),
            utf8(to, b, sizeof b));
    return 0;
}

/* The achievements the player has are beside the normal place's saves
 * (achievements.c); the saves count without them, so a failure is only said. */
static void import_achievements(const pchar *dir)
{
    pchar from[PATHS], to[PATHS];
    if (default_system_dir(from) && join(from, from, P("ssx3-achievements.json")) && exists(from)
            && join(to, dir, P("ssx3-achievements.json")) && !exists(to) && !copy_file(from, to))
        log_msg(LOG_WARN, "SAVE", "the achievements could not be copied to the portable folder");
}

/* The system directory for xbox_path_init (UTF-8): the portable folder, or
 * NULL for the toolkit's own place. Only called without RECOMP_SYSTEM_DIR. */
const char *ssx3_PortableSystemDir(const char *game_dir)
{
    static char s_dir[1100];
    const char *own = getenv("RECOMP_SAVE_DIR");
    pchar dir[PATHS], done[PATHS], game[PATHS], p[PATHS];
    const char *why;
    if (!usable(&why)) {
        if (why && portable_path(dir))
            log_msg(LOG_WARN, "SAVE", "the portable folder %s is not used (%s): the game plays with the saves in the normal place",
                    utf8(dir, s_dir, sizeof s_dir), why);
        return NULL;
    }
    if (!portable_path(dir) || !join(done, dir, P("imported.txt")))
        return NULL;
    if (!(own && *own)) {       /* the saves are in the folder too */
        if (!exists(done)) {
            FILE *f;
#ifdef _WIN32
            if (!MultiByteToWideChar(CP_ACP, 0, game_dir, -1, game, PATHS))
                game[0] = 0;
#else
            snprintf(game, sizeof game, "%s", game_dir);
#endif
            /* TDATA first: SSX 3 keeps nothing in it, so if only UDATA fails
             * nothing is lost, and the next start tries again. */
            if (!import_tree(dir, game, P("TDATA")) || !import_tree(dir, game, P("UDATA"))) {
                log_msg(LOG_WARN, "SAVE", "the portable folder is not used this time: the game plays with the saves "
                        "where they were");
                return NULL;
            }
            import_achievements(dir);
#ifdef _WIN32
            f = _wfopen(done, L"w");
#else
            f = fopen(done, "w");
#endif
            if (f) {
                fputs("The game keeps its saves (UDATA) and its emulated hard disk in this folder.\n"
                      "The saves you had elsewhere were copied here once; this file says that is done.\n"
                      "New version in a new folder: copy this folder to it before you play. The\n"
                      "Partition files can stay behind: the game makes new ones.\n", f);
                fclose(f);
            }
        }
        /* There from the start, or the toolkit keeps using a UDATA in the
         * game folder (kernel_path.c, s_user_in_game). */
        if (!join(p, dir, P("UDATA")) || !make_dir(p) || !join(p, dir, P("TDATA")) || !make_dir(p))
            return NULL;
    }
    return utf8(dir, s_dir, sizeof s_dir);
}
