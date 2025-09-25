// Buffer cache.
//
// The buffer cache is a linked list of buf structures holding
// cached copies of disk block contents.  Caching disk blocks
// in memory reduces the number of disk reads and also provides
// a synchronization point for disk blocks used by multiple processes.
//
// Interface:
// * To get a buffer for a particular disk block, call bread.
// * After changing buffer data, call bwrite to write it to disk.
// * When done with the buffer, call brelse.
// * Do not use the buffer after calling brelse.
// * Only one process at a time can use a buffer,
//     so do not keep them longer than necessary.


#include "types.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "riscv.h"
#include "defs.h"
#include "fs.h"
#include "buf.h"

#define NBUCKET 13
#define HASH(id) (id%NBUCKET)

struct hashbuf {
  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.
  struct buf head;       // 头节点
  struct spinlock lock;  // 锁
};

struct {
  struct buf buf[NBUF];
  struct hashbuf buckets[NBUCKET];
} bcache;

void
binit(void)
{
  struct buf *b;
  char lockname[16];

  for (int i = 0; i < NBUCKET; i++) {
    snprintf(lockname, sizeof(lockname), "bcache_%d", i);
    initlock(&bcache.buckets[i].lock, lockname);
    bcache.buckets[i].head.prev = &bcache.buckets[i].head;
    bcache.buckets[i].head.next = &bcache.buckets[i].head;
  }


  for(b = bcache.buf; b < bcache.buf + NBUF; b++){
    //  使用头插法初始化缓冲区列表，全部放到key=0的桶
    b->next = bcache.buckets[0].head.next;
    b->prev = &bcache.buckets[0].head;
    initsleeplock(&b->lock, "buffer");
    bcache.buckets[0].head.next->prev = b;
    bcache.buckets[0].head.next = b;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.
// 直接遍历，找到没有引用且
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  int bid = HASH(blockno);
  // 先上桶锁
  // printf("bget:acquire bucket %d\n", bid);
  acquire(&bcache.buckets[bid].lock);

  // Is the block already cached?
  // 这里是使用头节点作为哨兵数
  for(b = bcache.buckets[bid].head.next; b != &bcache.buckets[bid].head; b = b->next){
    if(b->dev == dev && b->blockno == blockno){
      b->refcnt++;

      // 记录时间戳
      acquire(&tickslock);
      b->timestamp = ticks;
      release(&tickslock);

      release(&bcache.buckets[bid].lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.
  // 利用时间戳查找
  b = 0;
  struct buf *lru = 0;
  int cycle = 0; // 遍历次数
  for (int i = bid; cycle != NBUCKET; i = (i + 1) % NBUCKET) {
    cycle++;
    // 当前的散列桶不需要重新获取锁，避免多次获取同一个锁
    if (i != bid) {
      // 如果桶a持有自己的锁，再申请桶b的锁，与此同时如果桶b持有自己的锁，再申请桶a的锁就会造成死锁
      if (!holding(&bcache.buckets[i].lock)) {
        // printf("bget_not_cache:acquire bucket %d\n", i);
        acquire(&bcache.buckets[i].lock);
      } else {
        // 锁被其他线程争用了，跳过这个
        continue;
      }
    }

    // 从头开始找，LRU算法找到牺牲者
    for(lru = bcache.buckets[i].head.next; lru != &bcache.buckets[i].head; lru = lru->next){
      if (lru->refcnt == 0) { // 没有被引用
        // b 还没初始化
        if (b == 0) {
          b = lru;
        } else if (lru->timestamp < b->timestamp) {
          // 找到最远的时间戳
          b = lru;
        }
      }
    }

    if (b) {
      // 找到了
      if (i != bid){
        //  从其他散列桶拿，插到头节点
        // printf("bget_fetch from other:acquire bucket %d\n", bid);
        b->next->prev = b->prev;
        b->prev->next = b->next;
        release(&bcache.buckets[i].lock);

        b->next = bcache.buckets[bid].head.next;
        b->prev = &bcache.buckets[bid].head;
        bcache.buckets[bid].head.next->prev = b;
        bcache.buckets[bid].head.next = b;
      }

      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;

      acquire(&tickslock);
      b->timestamp = ticks;
      release(&tickslock);

      release(&bcache.buckets[bid].lock);
      acquiresleep(&b->lock);
      return b;
    } else {
      // 没有找到，释放锁
      if (i != bid)
        release(&bcache.buckets[i].lock);
    } 
  }
  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if(!b->valid) {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void
bwrite(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.
// 修改，不再获取全局锁
void
brelse(struct buf *b)
{
  if(!holdingsleep(&b->lock))
    panic("brelse");
  releasesleep(&b->lock);

  // acquire(&bcache.lock);
  int bid = HASH(b->blockno);
  // printf("acquire bucket %d\n", bid);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt--;
  // 直接使用时间戳判断LRU
  // if (b->refcnt == 0) {
  //   // no one is waiting for it.
  //   b->next->prev = b->prev;
  //   b->prev->next = b->next;
  //   b->next = bcache.head.next;
  //   b->prev = &bcache.head;
  //   bcache.head.next->prev = b;
  //   bcache.head.next = b;
  // }
  // 时间上锁
  acquire(&tickslock);
  b->timestamp = ticks;
  release(&tickslock);
  
  // release(&bcache.lock);
  release(&bcache.buckets[bid].lock);
}

// 虽然 brelse 不需要引用计数了
// 这两个函数还是需要
void
bpin(struct buf *b) {
  int bid = HASH(b->blockno);
  // acquire(&bcache.lock);
  // printf("acquire bucket %d\n", bid);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt++;
  // release(&bcache.lock);
  release(&bcache.buckets[bid].lock);
}

void
bunpin(struct buf *b) {
  int bid = HASH(b->blockno);
  // acquire(&bcache.lock);
  // printf("acquire bucket %d\n", bid);
  acquire(&bcache.buckets[bid].lock);
  b->refcnt--;
  // release(&bcache.lock);
  release(&bcache.buckets[bid].lock);
}


