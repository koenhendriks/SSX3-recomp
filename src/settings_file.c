/*
 * settings_file.c - the player's settings in a file that RecompLauncher's
 * game page and the F1 menu both change.
 *
 * RECOMP_SETTINGS names it (recomplauncher.json: {data}/settings.ini). Each
 * line is RECOMP_<NAME>=<value>, a setting of README's table; "auto" is the
 * game's own default, as when the line is not there. RecompLauncher edits the
 * file line by line before a start and reads it again when the game closes, so
 * what "Save as launcher defaults" writes shows on its page.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#define set_env(n, v) _putenv_s((n), (v))
#else
#define set_env(n, v) setenv((n), (v), 1)
#endif

static const char *file_path(void)
{
    const char *p = getenv("RECOMP_SETTINGS");
    return p && *p ? p : NULL;
}

int ssx3_SettingsFileOn(void) { return file_path() != NULL; }

/* A line's name and value, both trimmed in place; 0 = not a setting. */
static int split(char *line, char **name, char **value)
{
    char *eq = strchr(line, '='), *e;
    if (!eq)
        return 0;
    *eq = 0;
    line += strspn(line, " \t");
    for (e = eq; e > line && (e[-1] == ' ' || e[-1] == '\t'); )
        *--e = 0;
    *name = line;
    *value = eq + 1 + strspn(eq + 1, " \t");
    for (e = *value + strlen(*value); e > *value && strchr(" \t\r\n", e[-1]); )
        *--e = 0;
    return !strncmp(line, "RECOMP_", 7);
}

/* At the start, before anything reads a setting. One given with the start (an
 * argument, the environment) goes before the file. */
void ssx3_SettingsFileLoad(void)
{
    char line[512], *name, *value;
    FILE *f = file_path() ? fopen(file_path(), "r") : NULL;
    if (!f)
        return;
    while (fgets(line, sizeof line, f))
        if (split(line, &name, &value) && *value && strcmp(value, "auto") && !getenv(name))
            set_env(name, value);
    fclose(f);
}

/* The file's value for a setting; "auto" when it has none. */
void ssx3_SettingsFileGet(const char *want, char *out, size_t n)
{
    char line[512], *name, *value;
    FILE *f = file_path() ? fopen(file_path(), "r") : NULL;
    snprintf(out, n, "auto");
    while (f && fgets(line, sizeof line, f))
        if (split(line, &name, &value) && !strcmp(name, want) && *value)
            snprintf(out, n, "%s", value);
    if (f)
        fclose(f);
}

/* Writes `count` settings, every other line stays. 0 = could not. */
int ssx3_SettingsFileSet(const char *const *names, const char *const *values, int count)
{
    char line[512], copy[512], tmp[1024], *name, *value, done[64] = {0};
    const char *path = file_path();
    FILE *in, *out;
    int i, ok;
    if (!path || count > (int)sizeof done || snprintf(tmp, sizeof tmp, "%s.new", path) >= (int)sizeof tmp)
        return 0;
    if (!(out = fopen(tmp, "w")))
        return 0;
    in = fopen(path, "r");
    while (in && fgets(line, sizeof line, in)) {
        memcpy(copy, line, sizeof copy);
        i = count;
        if (split(copy, &name, &value))
            for (i = 0; i < count && strcmp(name, names[i]); i++)
                ;
        if (i == count) {
            fputs(line, out);
            if (line[0] && line[strlen(line) - 1] != '\n')
                fputc('\n', out);
        } else if (!done[i]++) {
            fprintf(out, "%s=%s\n", names[i], values[i]);
        }
    }
    if (in)
        fclose(in);
    for (i = 0; i < count; i++)
        if (!done[i])
            fprintf(out, "%s=%s\n", names[i], values[i]);
    ok = !ferror(out);
    ok = fclose(out) == 0 && ok;
#ifdef _WIN32
    ok = ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
#else
    ok = ok && rename(tmp, path) == 0;
#endif
    if (!ok)
        remove(tmp);
    return ok;
}
