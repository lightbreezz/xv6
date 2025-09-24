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

struct  refcnt// 引用计数
{
  struct spinlock lock;
  int cnt[PHYSTOP / PGSIZE]; // 每一页的引用计数：分配了很多很多，后面有空再改进
}ref_cnt;


void
kinit()
{
  initlock(&kmem.lock, "kmem");
  initlock(&ref_cnt.lock, "ref_cnt");
  freerange(end, (void*)PHYSTOP);
}

void
freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char*)PGROUNDUP((uint64)pa_start);
  for(; p + PGSIZE <= (char*)pa_end; p += PGSIZE){
    ref_cnt.cnt[((uint64)p) / PGSIZE] = 1; // 引用计数置1，方便kfree函数进行释放
    kfree((void*)p);
  }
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

  acquire(&ref_cnt.lock);
  --ref_cnt.cnt[((uint64)pa) / PGSIZE]; // 引用计数减1
  // release(&ref_cnt.lock); // 读应该不需要上锁？
  if(ref_cnt.cnt[((uint64)pa) / PGSIZE] == 0) { // 引用计数为0，真正释放
    release(&ref_cnt.lock);
   
    // Fill with junk to catch dangling refs.
    memset(pa, 1, PGSIZE);

    r = (struct run*)pa;

    acquire(&kmem.lock);
    r->next = kmem.freelist;
    kmem.freelist = r;
    release(&kmem.lock);
  } else {
    release(&ref_cnt.lock);
  }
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
  if(r){
    kmem.freelist = r->next;
    acquire(&ref_cnt.lock);
    ref_cnt.cnt[((uint64)r) / PGSIZE] = 1; // 引用计数置1
    release(&ref_cnt.lock);
  }
  release(&kmem.lock);

  if(r)
    memset((char*)r, 5, PGSIZE); // fill with junk
  return (void*)r;
}

// 判断一个页表是否为COW页面
// 1 表示是COW页面，0表示不是
int 
is_cowpage(pagetable_t pagetable, uint64 va)
{
  if (va >= MAXVA)
    return -1;
  pte_t *pte = walk(pagetable, va, 0);
  if (pte == 0)
    return -1;
  if ((*pte & PTE_V) == 0)
    return -1;
  return (*pte & PTE_COW) == 0 ? 0 : 1;
}

// COW 分配函数
// 返回地址s
void*
cowalloc(pagetable_t pagetable, uint64 va)
{
  if (va % PGSIZE != 0)
    panic("cowalloc: not aligned");
  
  uint64 pa = walkaddr(pagetable, va);
  if (pa == 0)
    return 0;
  pte_t *pte = walk(pagetable, va, 0);
  if(ref_cnt.cnt[pa / PGSIZE] == 1){
    *pte |= PTE_W; // 只有一个引用，直接改为可写
    *pte &= ~PTE_COW;
    return (void*)pa;
  } else {
    // 多个进程存在引用，重新分配一页
    char *mem;
    if((mem = kalloc()) == 0)
      return 0;
    // 复制内容
    memmove(mem, (char*)pa, PGSIZE);
     // 清除PTE_V，否则在mappagges中会判定为remap
     // 需要为虚拟地址分配一个新的物理页，并用 mappages 重新建立映射。
    *pte &= ~PTE_V;

    if (mappages(pagetable, va, PGSIZE, (uint64)mem, (PTE_FLAGS(*pte) | PTE_W) & ~PTE_COW) < 0) {
      kfree(mem);
      *pte |= PTE_V; // 重新设置PTE_V
      return 0;
    }

    kfree((void*)pa); // 这里就是直接将引用计数减少一页
    return mem;
  }

}

int
addrefcnt(void *pa)
{
  if(((uint64)pa % PGSIZE) != 0 || (char*)pa < end || (uint64)pa >= PHYSTOP)
    return -1;

  acquire(&ref_cnt.lock);
  ++ref_cnt.cnt[((uint64)pa) / PGSIZE]; // 引用计数加1
  release(&ref_cnt.lock);
  return 0;
}