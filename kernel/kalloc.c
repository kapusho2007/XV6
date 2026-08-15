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

struct run
{
  struct run *next;
};

struct
{
  struct spinlock locks[NCPU];
  struct run *freelists[NCPU];
} kmem;

void kinit()
{

  for (int id = 0; id < NCPU; id++)
  {
    initlock(&kmem.locks[id], "kmem");
  }

  freerange(end, (void *)PHYSTOP);
}

void freerange(void *pa_start, void *pa_end)
{
  char *p;
  p = (char *)PGROUNDUP((uint64)pa_start);
  for (; p + PGSIZE <= (char *)pa_end; p += PGSIZE)
    kfree(p);
}

// Free the page of physical memory pointed at by pa,
// which normally should have been returned by a
// call to kalloc().  (The exception is when
// initializing the allocator; see kinit above.)
void kfree(void *pa)
{
  struct run *r;

  if (((uint64)pa % PGSIZE) != 0 || (char *)pa < end || (uint64)pa >= PHYSTOP)
    panic("kfree");

  // Fill with junk to catch dangling refs.
  memset(pa, 1, PGSIZE);

  r = (struct run *)pa;

  push_off();

  int id = cpuid();

  acquire(&kmem.locks[id]);
  r->next = kmem.freelists[id];
  kmem.freelists[id] = r;
  release(&kmem.locks[id]);

  pop_off();
}

// Allocate one 4096-byte page of physical memory.
// Returns a pointer that the kernel can use.
// Returns 0 if the memory cannot be allocated.
void *
kalloc(void)
{
  struct run *r = 0;

  push_off();

  int id = cpuid();

  acquire(&kmem.locks[id]);
  r = kmem.freelists[id];
  if (r)
  {
    kmem.freelists[id] = r->next;
    release(&kmem.locks[id]);
  }
  else
  {
    release(&kmem.locks[id]);
    for (int i = 0; i < NCPU; i++)
    {
      if (i == id)
      {
        continue;
      }

      acquire(&kmem.locks[i]);

      struct run *page_tmp;

      if (kmem.freelists[i])
      {
        int num = 0;

        page_tmp = kmem.freelists[i];

        for (num = 0; page_tmp != 0; num++)
        {
          page_tmp = page_tmp->next;
        }

        num = (num - 2) / 2;
        page_tmp = kmem.freelists[i];
        for (int i = 0; i < num; i++)
        {
          page_tmp = page_tmp->next;
        }
        if (page_tmp->next)
        {

          if (page_tmp->next->next)
          {
            struct run *page_tmp_2 = page_tmp->next->next;

            r = page_tmp->next;

            page_tmp->next = 0;

            release(&kmem.locks[i]);
            acquire(&kmem.locks[id]);
            kmem.freelists[id] = page_tmp_2;
            release(&kmem.locks[id]);

            goto lable;
          }
          else
          {
            r = page_tmp->next;
            page_tmp->next = 0;
            release(&kmem.locks[i]);
            goto lable;
          }
        }
      }
      release(&kmem.locks[i]);
    }
  }

lable:
  pop_off();

  if (r)
    memset((char *)r, 5, PGSIZE); // fill with junk
  return (void *)r;
}
