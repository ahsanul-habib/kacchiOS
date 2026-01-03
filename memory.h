/* memory.h - memory management definitions */

#ifndef _MEMORY_H_
#define _MEMORY_H_

#include "types.h"

/* Memory layout constants */
#define	NBPG		4096		/* number of bytes per page	*/
#define	HEAP_START	0x00200000	/* 2MB - heap start address	*/
#define	HEAP_SIZE	0x01E00000	/* 30MB - total heap size	*/
#define	STKSIZE		4096		/* stack size (4KB per process)	*/
#define	MAXBLKS		1024		/* maximum heap blocks		*/

/* Memory block states */
#define	MFREE		1		/* block is free		*/
#define	MUSED		0		/* block is allocated		*/

/* Memory block structure */
struct	memblk	{
	struct	memblk	*mnext;		/* pointer to next block	*/
	uint32_t	mlen;		/* size of this memory block	*/
};

extern	struct	memblk	memlist;	/* head of free memory list	*/
extern	void		*minheap;	/* start of heap area		*/
extern	void		*maxheap;	/* end of heap area		*/

/* Memory manager functions */
extern	void		meminit(void);
extern	char		*getmem(uint32_t nbytes);
extern	void		*getstk(uint32_t nbytes);
extern	int32_t		freemem(char *blkaddr, uint32_t nbytes);
extern	int32_t		freestk(void *blkaddr, uint32_t nbytes);
extern	void		memstat(void);

#endif
