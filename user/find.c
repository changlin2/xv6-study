#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fs.h"
#include "user/user.h"

char*
fmtname(char *path)
{
  char *p;

  // Find first character after last slash.
  for(p=path+strlen(path); p >= path && *p != '/'; p--)
    ;

    if(p >= path && *p == '/') return p + 1;
    else return path;
}

void find(char *path, char *filename)
{
    int fd;
    struct stat st;
    char buf[512];
    char *p;
    struct dirent de;

    if((fd = open(path, 0)) < 0){
        // printf("%d\n", fd);
        printf("find: cannot open %s\n", path);
        return;
    }

    if(fstat(fd, &st) < 0){
        printf("find: cannot stat %s\n", path);
        close(fd);
        return;
    }

    switch(st.type){
        case T_DEVICE:
        case T_FILE:
            if(strcmp(fmtname(path), filename) == 0){
                printf("%s\n", path);
            }
            close(fd);
            return;
        case T_DIR:
            if(strlen(path) + 1 +DIRSIZ + 1 > sizeof(buf)){
                printf("find: path too long\n");
                break;
            }
            memset(buf, 0, sizeof(buf));
            strcpy(buf, path);
            p = buf + strlen(buf);
            *p++ = '/';
            while(read(fd, &de, sizeof(de)) == sizeof(de)){
                if(de.inum == 0) continue;

                memmove(p, de.name, DIRSIZ);
                p[DIRSIZ] = '\0';
                if(strcmp(de.name, ".") == 0 || strcmp(de.name, "..") == 0) continue;
                memmove(buf, path, strlen(path));

                find(buf, filename);
            }
            close(fd);
            break;
    }
}

int main(int argc, char *argv[])
{
    if(argc < 3){
        printf("Usage: find <path> <filename>\n");
        exit(1);
    }

    find(argv[1], argv[2]);
    exit(0);
}