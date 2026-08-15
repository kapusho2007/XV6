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

struct bucket
{
  struct spinlock lock;
  struct buf *head;
  struct buf *tail;
  int cnt;
};

struct
{
  struct spinlock lock1;
  struct spinlock lock2;
  struct buf buf[NBUF];

  // Linked list of all buffers, through prev/next.
  // Sorted by how recently the buffer was used.
  // head.next is most recent, head.prev is least.

  struct buf head;
  struct bucket buckets[13];
  int flag;

} bcache;

void binit(void)
{
  // struct buf *b;

  // initlock(&bcache.lock, "bcache");

  // // Create linked list of buffers
  // bcache.head.prev = &bcache.head;
  // bcache.head.next = &bcache.head;
  // for (b = bcache.buf; b < bcache.buf + NBUF; b++)
  // {
  //   b->next = bcache.head.next;
  //   b->prev = &bcache.head;
  //   initsleeplock(&b->lock, "buffer");
  //   bcache.head.next->prev = b;
  //   bcache.head.next = b;
  // }

  for (int i = 0; i < 13; i++)
  {
    initlock(&bcache.buckets[i].lock, "bcache.bucket");
    bcache.buckets[i].head = 0;
    bcache.buckets[i].tail = 0;
    bcache.buckets[i].cnt = 0;
  }
  // Create linked list of buffers

  initlock(&bcache.lock1, "bcache");
  initlock(&bcache.lock2, "bcache");
  struct buf *b;

  for (b = bcache.buf; b < bcache.buf + NBUF; b++)
  {

    initsleeplock(&b->lock, "buffer");

    b->next = 0;
    b->prev = bcache.buckets[0].tail;
    if (bcache.buckets[0].tail != 0)
      bcache.buckets[0].tail->next = b;
    else
      bcache.buckets[0].head = b;

    bcache.buckets[0].tail = b;
    bcache.buckets[0].cnt++;
  }
}

// Look through buffer cache for block on device dev.
// If not found, allocate a buffer.
// In either case, return locked buffer.

void remove_from_old(struct buf *buf, int index)
{

  if (buf->prev != 0)
  {
    buf->prev->next = buf->next;
  }
  else
  {
    bcache.buckets[index].head = buf->next;
  }

  if (buf->next != 0)
  {
    buf->next->prev = buf->prev;
  }
  else
  {
    bcache.buckets[index].tail = buf->prev;
  }

  bcache.buckets[index].cnt--;
  buf->next = 0;
  buf->prev = 0;
}

void add_buf(struct bucket *bucket, struct buf *buf)
{
  acquire(&bucket->lock);
  if (bucket->cnt == 0)
  {
    bucket->head = buf;
    buf->prev = 0;
    buf->next = 0;
    bucket->tail = buf;
    bucket->cnt++;
    release(&bucket->lock);
    return;
  }

  bucket->tail->next = buf;
  buf->prev = bucket->tail;

  buf->next = 0;
  bucket->tail = buf;

  bucket->cnt++;
  release(&bucket->lock);
}

static struct buf *
bget(uint dev, uint blockno)
{
start:
  int index = (dev + blockno) % 13;

  struct buf *b = 0;

  // //acquire(&bcache.lock);

  // // Is the block already cached?
  // for(b = bcache.head.next; b != &bcache.head; b = b->next){
  //   if(b->dev == dev && b->blockno == blockno){
  //     b->refcnt++;
  //     release(&bcache.lock);
  //     acquiresleep(&b->lock);
  //     return b;
  //   }
  // }
  acquire(&bcache.buckets[index].lock);
  b = (bcache.buckets[index].head);
  if (b != 0)
  {
    for (b = bcache.buckets[index].head; b != 0; b = b->next)
    {
      if (b->dev == dev && b->blockno == blockno)
      {
        b->refcnt++;
        release(&(bcache.buckets[index].lock));
        acquiresleep(&b->lock);
        return b;
      }
    }
  }

  release(&(bcache.buckets[index].lock));

  // Not cached.
  // Recycle the least recently used (LRU) unused buffer.

  acquire(&(bcache.lock2));
  while (bcache.flag == 1)
  {
    release(&(bcache.lock2));
    goto start;
  }

  acquire(&(bcache.lock1));
  bcache.flag = 1;

  for (int i = 0; i < 13; i++)
  {

    acquire(&(bcache.buckets[i].lock));
    for (b = bcache.buckets[i].head; b != 0; b = b->next)
    {
      if (b->refcnt == 0)
      {

        remove_from_old(b, i);
        b->dev = dev;
        b->blockno = blockno;
        b->valid = 0;
        b->refcnt = 1;

        release(&(bcache.buckets[i].lock));

        add_buf(&(bcache.buckets[index]), b);

        acquiresleep(&b->lock);

        bcache.flag = 0;

        release(&(bcache.lock1));
        release(&(bcache.lock2));
        return b;
      }
    }
    release(&(bcache.buckets[i].lock));
  }
  bcache.flag = 0;

  release(&(bcache.lock1));
  release(&(bcache.lock2));

  panic("bget: no buffers");
}

// Return a locked buf with the contents of the indicated block.
struct buf *
bread(uint dev, uint blockno)
{
  struct buf *b;

  b = bget(dev, blockno);
  if (!b->valid)
  {
    virtio_disk_rw(b, 0);
    b->valid = 1;
  }
  return b;
}

// Write b's contents to disk.  Must be locked.
void bwrite(struct buf *b)
{
  if (!holdingsleep(&b->lock))
    panic("bwrite");
  virtio_disk_rw(b, 1);
}

// Release a locked buffer.
// Move to the head of the most-recently-used list.

void brelse(struct buf *b)
{
  if (!holdingsleep(&b->lock))
    panic("brelse");

  releasesleep(&b->lock);

  int index = (b->blockno + b->dev) % 13;

  acquire(&bcache.buckets[index].lock);

  b->refcnt--;

  release(&bcache.buckets[index].lock);
}

void bpin(struct buf *b)
{
  int index = (b->blockno + b->dev) % 13;

  acquire(&bcache.buckets[index].lock);
  b->refcnt++;
  release(&bcache.buckets[index].lock);
}

void bunpin(struct buf *b)
{
  int index = (b->blockno + b->dev) % 13;

  acquire(&bcache.buckets[index].lock);
  b->refcnt--;
  release(&bcache.buckets[index].lock);
}
