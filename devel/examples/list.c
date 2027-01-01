// list.c: shows a directory with sizes, the largest files first. Only standard functions of
// Unix, so the same source works on Retro-DOS and on the Mac
// Retro-DOS: tcc list.c        macOS or Linux: cc list.c -o list

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

struct file {
    char *name;
    long  size;
};

static int compare(const void *a, const void *b)
{
    const struct file *x = a, *y = b;
    if (x->size != y->size) return x->size < y->size ? 1 : -1;
    return strcmp(x->name, y->name);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : ".";
    struct file *files = 0;
    int count = 0;
    long total = 0;

    DIR *dir = opendir(path);
    if (!dir) {
        perror(path);               // for example: no such directory
        return 1;
    }
    for (struct dirent *entry; (entry = readdir(dir)); ) {
        char full[600];
        struct stat info;
        snprintf(full, sizeof full, "%s/%s", path, entry->d_name);
        if (stat(full, &info) != 0 || S_ISDIR(info.st_mode)) continue;
        files = realloc(files, (count + 1) * sizeof *files);
        if (!files) return 1;
        files[count].name = strdup(entry->d_name);
        files[count].size = info.st_size;
        total += files[count++].size;
    }
    closedir(dir);

    if (count) qsort(files, count, sizeof *files, compare);
    for (int i = 0; i < count; i++) printf("%10ld  %s\n", files[i].size, files[i].name);
    printf("%10ld  in %d files\n", total, count);
    return 0;
}
