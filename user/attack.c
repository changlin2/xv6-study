#include "kernel/types.h"
#include "kernel/fcntl.h"
#include "user/user.h"
#include "kernel/riscv.h"

#define MEMSIZE (1 << 20)
#define PRINTABLE(c) ((c) >= 32 && (c) <= 126)

void
find_string(char* buf, int size)
{
  int start = -1;
  for(int i = 0; i < size; i++){
    if(PRINTABLE(*(buf+i))){
      if(start == -1) start = i;
    }else{
      if(start != -1 && (i - start) >= 4){
      write(1, buf + start, i - start);
      write(1, "\n", 1);
      } 
      start = -1;
    }
  }
}

int
main(int argc, char *argv[])
{
  // Your code here.
  char *p = sbrk(0);
  sbrk(MEMSIZE);

  find_string(p, MEMSIZE);
  exit(1);
}
