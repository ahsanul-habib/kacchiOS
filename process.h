/* process.h - process management definitions */

#ifndef _PROCESS_H_
#define _PROCESS_H_

#include "types.h"

/* Process state constants */
#define	PR_FREE		0		/* process table entry is unused */
#define	PR_CURR		1		/* process is currently running	*/
#define	PR_READY	2		/* process is on ready queue	*/
#define	PR_SUSP		3		/* process is suspended		*/
#define	PR_WAIT		4		/* process is waiting		*/
#define	PR_TERM		5		/* process has terminated	*/

/* Process priority constants */
#define	MINPRIO		0		/* minimum priority		*/
#define	MAXPRIO		99		/* maximum priority		*/
#define	INITPRIO	50		/* initial priority		*/

/* Maximum number of processes */
#define	NPROC		32		/* number of processes		*/

/* Process name length */
#define	PNMLEN		16		/* length of process name	*/

/* CPU context structure */
struct	context {
	uint32_t	eax;		/* general purpose registers	*/
	uint32_t	ebx;
	uint32_t	ecx;
	uint32_t	edx;
	uint32_t	esi;
	uint32_t	edi;
	uint32_t	ebp;
	uint32_t	esp;
	uint32_t	eip;		/* instruction pointer		*/
	uint32_t	eflags;		/* flags register		*/
	uint32_t	cs;		/* segment registers		*/
	uint32_t	ds;
	uint32_t	es;
	uint32_t	fs;
	uint32_t	gs;
	uint32_t	ss;
};

/* Process table entry structure */
struct	procent	{
	uint16_t	prstate;	/* process state: PR_CURR, etc.	*/
	uint16_t	prprio;		/* process priority		*/
	char		prname[PNMLEN];	/* process name			*/
	uint32_t	prstkbase;	/* base of run-time stack	*/
	uint32_t	prstklen;	/* stack length in bytes	*/
	uint32_t	prstkptr;	/* current stack pointer	*/
	struct context	prctx;		/* saved CPU context		*/
	uint32_t	prcputime;	/* CPU time consumed		*/
	uint32_t	prreqtime;	/* required time to complete	*/
	uint32_t	prwaittime;	/* time spent waiting		*/
	uint32_t	prage;		/* age for priority aging	*/
	uint32_t	prquantum;	/* time quantum			*/
};

/* Process table */
extern	struct	procent proctab[];
extern	int32_t	prcount;		/* currently active processes	*/
extern	int32_t	currpid;		/* ID of currently executing process */

/* Pointer to currently executing process */
#define	pcurrent	(&proctab[currpid])

/* Process initialization */
extern	void	prcinit(void);

/* Process creation and termination */
extern	int32_t	create(char *name, int32_t (*func)(void), uint32_t ssize, 
			uint16_t prio, uint32_t reqtime);
extern	int32_t	kill(int32_t pid);
extern	void	exit(int32_t code);

/* Process state control */
extern	int32_t	suspend(int32_t pid);
extern	int32_t	resume(int32_t pid);
extern	int32_t	ready(int32_t pid);

/* Process queries */
extern	int32_t	getpid(void);
extern	int32_t	getprio(int32_t pid);
extern	int32_t	chprio(int32_t pid, uint16_t newprio);

/* Ready queue management */
extern	int32_t	qhead;			/* head of ready queue		*/
extern	int32_t	qtail;			/* tail of ready queue		*/

/* Queue manipulation */
extern	int32_t	enqueue(int32_t pid);
extern	int32_t	dequeue(void);
extern	int32_t	queuetab[];		/* queue implementation		*/

/* Process utilities */
extern	void	printprocs(void);
extern	void	printpid(int32_t pid);

#endif

