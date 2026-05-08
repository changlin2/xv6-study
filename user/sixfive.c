#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[])
{
    if(argc < 2){
        printf("Usage: %s <filename...>\n", argv[0]);
        exit(1);
    }

    for(int i = 1; i < argc; i++){
        int fd = open(argv[i], 0);//O_RDONLY
        if(fd < 0){
            printf("Error: cannot open file\n");
            exit(1);
        }
        char c = 0;
        int num = 0;
        int in_num = 0;
        
        while(read(fd, &c, 1)){
            if(c >= '0' && c <= '9'){
                num = num * 10 + (c - '0');
                in_num = 1;
            }else{
                if(in_num == 1){
                    if(num % 5 == 0 || num % 6 == 0){
                        printf("%d\n", num);
                    }
                    num = 0;
                    in_num = 0;
                }
            }
        }
        if(in_num){
            if(num % 5 == 0 || num % 6 == 0)
            printf("%d\n", num);
        }
        close(fd);
    }
    exit(0);
}