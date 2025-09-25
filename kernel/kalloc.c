// Physical memory allocator, for user processes,
// kernel stacks, page-table pages,
// and pipe buffers. Allocates whole 4096-byte pages.

#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "riscv.h"
#include "defs.h"
#include "proc.h"

void freerange(void *pa_start, void *pa_end);

extern char end[]; // first address after kernel.
                   // defined by kernel.ld.

struct run {
  struct run *next;
};
// Each CPU has its own free list.
struct {
  struct spinlock lock;
  // struct spinlock steal_lock; // 窃取锁，避免相互窃取
  struct run *freelist;
} kmem[NCPU];

void
kinit()
{
  // initlock(&kmem.lock, "kmem");
  char lockname[10];
  for(int i = 0;i < NCPU; i++) {
    snprintf(lockname, sizeof(lockname), "kmem_%d", i);
    initlock(&kmem[i].lock, lockname);
    // initlock(&kmem[i].steal_lock, lockname + 's');
  }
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

// Free the page of physical memory pointed at by v,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void
kfree(void *pa)
{
  struct run *r;

  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run*)pa;

  //关中断
  push_off();
  int id = cpuid();
  //关中断不等于线程安全
  //CPU不会切换到其他任务 其他CPU可能访问临界区
  acquire(&kmem[id].lock);
  r->next = kmem[id].freelist;
  kmem[id].freelist = r;
  release(&kmem[id].lock);
  pop_off();
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r;

  push_off();
  int id = cpuid();
  //关中断不等于线程安全
  //CPU不会切换到其他任务 其他CPU可能访问临界区
  acquire(&kmem[id].lock);
  r = kmem[id].freelist;
  if(r){
    kmem[id].freelist = r->next;
  }
  else {
    //本CPU空了 去其他CPU拿
    for(int i = 0; i < NCPU; i++) {
      if(i == id)
        continue;
      acquire(&kmem[i].lock);
      r = kmem[i].freelist;
      if(r) {
        kmem[i].freelist = r->next;
        release(&kmem[i].lock);
        break;
      }
      release(&kmem[i].lock);
    //   // 统计CPU的空闲页数
    //   int count = 0;
    //   struct run *cur = kmem[i].freelist;
    //   while(cur) {
    //     count++;
    //     cur = cur->next;
    //   }
    //   if(count <= 64) {
    //     // 空闲页数太少 不窃取
    //     release(&kmem[i].lock);
    //     continue;
    //   }
    //   int half = count / 2; // 窃取一半
    //   struct run *prev = 0;
    //   cur = kmem[i].freelist;
    //   for(int j = 0; j < half; j++) {
    //     prev = cur;
    //     cur = cur->next;
    //   }
    //   // prev是窃取的最后一个
    //   // cur是返回值
    //   // cur->next是窃取后剩下的
    //   if(prev) {
    //     r = kmem[i].freelist;
    //     kmem[i].freelist = cur;
    //     prev->next = 0; // 截断
    //     // 拿回来
    //     kmem[id].freelist = r->next;
    //   }
    //   release(&kmem[i].lock);
    //   break;
    // }
    }
  }
  release(&kmem[id].lock);
  pop_off();

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}
