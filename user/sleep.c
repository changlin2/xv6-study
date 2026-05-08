#include "kernel/types.h"
#include "user/user.h"

int main(int argc, char *argv[])
{    
    if(argc != 2){
        printf("Usage: sleep <ticks>\n");
        exit(1);
    }
    pause(atoi(argv[1]));
    // int sleep_ticks = atoi(argv[1]);
    // int start_time = uptime();
    
    // while((uptime() - start_time) < sleep_ticks){
    //     pause();
    // }
    exit(0);
}