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

void find(char *path, char *filename, char* a, char **cmd)
{
    int fd;
    struct stat st;
    char buf[512];
    char *p;
    struct dirent de;
    char *argv[32];
    int pid;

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
                //exec code here
                    if(strcmp(a, "-exec") == 0 && cmd != 0){
                        int i = 0;
                        while(cmd[i] != 0 && i < 30){
                            argv[i] = cmd[i];
                            i++;
                        }
                        argv[i] = path;
                        argv[i + 1] = 0;
                        pid = fork();
                        if(pid == 0){
                            exec(argv[0], argv);
                            printf("child %d is done\n", pid);
                            exit(0);
                        }else if(pid > 0){
                            pid = wait(0);
                        }
                    }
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

                find(buf, filename, a, cmd);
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
    if(argc > 4 && strcmp(argv[3],"-exec") == 0){
        find(argv[1], argv[2], argv[3], &argv[4]);
    }else{
        find(argv[1], argv[2], "\0", 0);
    }

    exit(0);
}