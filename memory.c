/* memory.c - memory management routines */

#include "memory.h"
#include "string.h"
#include "serial.h"

/* Global memory list */
struct	memblk	memlist;		/* head of free memory list	*/
void	*minheap;			/* start of heap area		*/
void	*maxheap;			/* end of heap area		*/

/* Roundmb to multiple of 4 bytes */
#define	roundmb(x)	(uint32_t)( (((uint32_t)(x)) + 3) & (~3) )


/*------------------------------------------------------------------------
 * meminit - initialize memory manager
 *------------------------------------------------------------------------
 */
void	meminit(void)
{
	struct	memblk	*memptr;	/* memory block pointer		*/

	/* Initialize heap boundaries */
	minheap = (void *)HEAP_START;
	maxheap = (void *)(HEAP_START + HEAP_SIZE);

	/* Initialize the memory list as one big free block */
	memlist.mnext = (struct memblk *)minheap;
	memptr = memlist.mnext;
	memptr->mnext = (struct memblk *)NULL;
	memptr->mlen = (uint32_t)maxheap - (uint32_t)minheap;

	serial_puts("[MEMORY] Memory manager initialized\n");
	serial_puts("[MEMORY] Heap: 0x");
	serial_put_hex((uint32_t)minheap);
	serial_puts(" - 0x");
	serial_put_hex((uint32_t)maxheap);
	serial_puts(" (");
	serial_put_dec(HEAP_SIZE / 1024 / 1024);
	serial_puts(" MB)\n");
}

/*------------------------------------------------------------------------
 * getmem - allocate heap memory, returning lowest address
 *------------------------------------------------------------------------
 */
char	*getmem(
	  uint32_t	nbytes		/* size in bytes		*/
	)
{
	struct	memblk	*prev, *curr, *leftover;

	if (nbytes == 0) {
		return (char *)NULL;
	}

	nbytes = (uint32_t) roundmb(nbytes);	/* round to multiple of 4	*/

	prev = &memlist;
	curr = memlist.mnext;

	/* Scan list for first fit */
	while (curr != NULL) {
		if (curr->mlen == nbytes) {
			/* Block is exact fit */
			prev->mnext = curr->mnext;
			return (char *)(curr);

		} else if (curr->mlen > nbytes) {
			/* Block is too big - split it */
			leftover = (struct memblk *)((uint32_t)curr + nbytes);
			prev->mnext = leftover;
			leftover->mnext = curr->mnext;
			leftover->mlen = curr->mlen - nbytes;
			return (char *)(curr);
		}
		prev = curr;
		curr = curr->mnext;
	}

	return (char *)NULL;		/* no block found		*/
}

/*------------------------------------------------------------------------
 * getstk - allocate stack memory, returning highest address
 *------------------------------------------------------------------------
 */
void	*getstk(
	  uint32_t	nbytes		/* size in bytes		*/
	)
{
	struct	memblk	*prev, *curr;
	struct	memblk	*fits, *fitsprev;
	uint32_t	top;

	if (nbytes == 0) {
		return (void *)NULL;
	}

	nbytes = (uint32_t) roundmb(nbytes);	/* round to multiple of 4	*/

	prev = &memlist;
	curr = memlist.mnext;
	fits = NULL;
	fitsprev = NULL;

	/* Scan list for block that fits (any fit will work) */
	while (curr != NULL) {
		if (curr->mlen >= nbytes) {
			fits = curr;
			fitsprev = prev;
		}
		prev = curr;
		curr = curr->mnext;
	}

	if (fits == NULL) {
		return (void *)NULL;	/* no block found		*/
	}

	/* Remove from list */
	if (fits->mlen == nbytes) {
		/* Block is exact fit */
		fitsprev->mnext = fits->mnext;
	} else {
		/* Block is too big - allocate from top */
		fits->mlen -= nbytes;
	}

	top = (uint32_t)fits + fits->mlen + nbytes;
	return (void *)top;
}

/*------------------------------------------------------------------------
 * freemem - free a memory block, merging with adjacent free blocks
 *------------------------------------------------------------------------
 */
int32_t	freemem(
	  char		*blkaddr,	/* address of block		*/
	  uint32_t	nbytes		/* size in bytes		*/
	)
{
	struct	memblk	*next, *prev, *block;

	if ((nbytes == 0) || ((uint32_t)blkaddr < (uint32_t)minheap)
			  || ((uint32_t)blkaddr > (uint32_t)maxheap)) {
		return -1;
	}

	nbytes = (uint32_t) roundmb(nbytes);
	block = (struct memblk *)blkaddr;

	prev = &memlist;
	next = memlist.mnext;

	/* Find position in free list */
	while ((next != NULL) && (next < block)) {
		prev = next;
		next = next->mnext;
	}

	/* Coalesce with next block if adjacent */
	if (((uint32_t)block + nbytes) == (uint32_t)next) {
		block->mlen = nbytes + next->mlen;
		block->mnext = next->mnext;
	} else {
		block->mlen = nbytes;
		block->mnext = next;
	}

	/* Coalesce with previous block if adjacent */
	if (((uint32_t)prev + prev->mlen) == (uint32_t)block) {
		prev->mlen += block->mlen;
		prev->mnext = block->mnext;
	} else {
		prev->mnext = block;
	}

	return 0;
}

/*------------------------------------------------------------------------
 * freestk - free stack memory allocated by getstk
 *------------------------------------------------------------------------
 */
int32_t	freestk(
	  void		*blkaddr,	/* address of top of stack	*/
	  uint32_t	nbytes		/* size in bytes		*/
	)
{
	/* Calculate actual starting address (stack grows down) */
	return freemem((char *)((uint32_t)blkaddr - nbytes), nbytes);
}

/*------------------------------------------------------------------------
 * memstat - print memory statistics
 *------------------------------------------------------------------------
 */
void	memstat(void)
{
	struct	memblk	*curr;
	uint32_t	total_free = 0;
	uint32_t	num_blocks = 0;
	uint32_t	largest = 0;

	curr = memlist.mnext;
	while (curr != NULL) {
		total_free += curr->mlen;
		num_blocks++;
		if (curr->mlen > largest) {
			largest = curr->mlen;
		}
		curr = curr->mnext;
	}

	serial_puts("\n=== Memory Statistics ===\n");
	serial_puts("Heap Total:  ");
	serial_put_dec(HEAP_SIZE / 1024);
	serial_puts(" KB\n");
	serial_puts("Heap Free:   ");
	serial_put_dec(total_free / 1024);
	serial_puts(" KB\n");
	serial_puts("Heap Used:   ");
	serial_put_dec((HEAP_SIZE - total_free) / 1024);
	serial_puts(" KB\n");
	serial_puts("Free Blocks: ");
	serial_put_dec(num_blocks);
	serial_puts("\n");
	serial_puts("Largest:     ");
	serial_put_dec(largest / 1024);
	serial_puts(" KB\n");
	serial_puts("========================\n\n");
}

