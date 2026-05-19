// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};

struct {
  struct spinlock lock;
  struct run *freelist;
} kmem;

void
kinit()
{
  initlock(&kmem.lock, "kmem");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;
// printf("kfree: %p\n", pa);  
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  acquire(&kmem.lock);  
  r->next = kmem.freelist;
  kmem.freelist = r;
  // 找到插入位置（升序）
  // struct run *prev = 0;
  // struct run *cur = kmem.freelist;
  // while (cur && (uint64)cur < (uint64)r) {
  //   prev = cur;
  //   cur = cur->next;
  // }
  // // 插入 r 在 prev 和 cur 之间
  // r->next = cur;
  // if (prev)
  //   prev->next = r;
  // else
  //   kmem.freelist = r;

  release(&kmem.lock);
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  acquire(&kmem.lock);
  r = kmem.freelist;
  if(r)
    kmem.freelist = r->next;
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}

// void *
// kalloc_super(void)
// {
//   struct run *r, *prev, *start;
//   int cnt;

//   acquire(&kmem.lock);

//   for (prev = 0, r = kmem.freelist; r; prev = r, r = r->next) {
//     start = r;
//     cnt = 1;
//     // 检查首地址是否对齐
//     if ((uint64)start & (SUPERPGSIZE - 1))
//       continue;
//     // 检查后续 511 个页是否连续
//     while (cnt < 512 && r->next && (uint64)r->next == (uint64)r - PGSIZE) {
//       r = r->next;
//       cnt++;
//     }
//     if (cnt == 512) {
//     // 找到符合条件的大块，从链表中删除这 512 页
//     if (prev)
//         prev->next = r->next;
//     else
//         kmem.freelist = r->next;
//     release(&kmem.lock);
//     memset((void*)start, 0, SUPERPGSIZE);
//     return (void *)start;
//     }  
//   }
//   release(&kmem.lock);
//   return 0;
// }

void
kfree_super(void *pa)
{
  // 检查对齐和范围
  if ((uint64)pa % SUPERPGSIZE != 0)
    panic("kfree_super: not aligned to superpage");
  if ((uint64)pa + SUPERPGSIZE > PHYSTOP)
    panic("kfree_super: out of physical memory range");

  // 将超级页拆分为 512 个普通页，逐个释放
  for (int i = 0; i < 512; i++) {
    kfree((char*)pa + i * PGSIZE);
  }
}

void *
kalloc_super(void)
{
  uint64 pa[512];
  void *p;

  // 尝试分配 512 个普通页
  for (int i = 0; i < 512; i++) {
    p = kalloc();
    if (p == 0) {
      // 失败则回滚已分配的页
      for (int j = 0; j < i; j++)
        kfree((void*)pa[j]);
      return 0;
    }
    pa[i] = (uint64)p;
  }

  // 检查是否物理连续且首地址 2MB 对齐
  for (int i = 1; i < 512; i++) {
    if (pa[i] != pa[i-1] + PGSIZE) {
      // 不连续，释放所有页并返回失败
      for (int j = 0; j < 512; j++)
        kfree((void*)pa[j]);
      return 0;
    }
  }
  if (pa[0] & (SUPERPGSIZE - 1)) {
    // 首地址未 2MB 对齐，释放所有页
    for (int j = 0; j < 512; j++)
      kfree((void*)pa[j]);
    return 0;
  }

  // 成功，清零并返回
  memset((void*)pa[0], 0, SUPERPGSIZE);
  return (void*)pa[0];
}