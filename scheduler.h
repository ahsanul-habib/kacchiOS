/* scheduler.h - scheduler and context switch definitions */

#ifndef _SCHEDULER_H_
#define _SCHEDULER_H_

#include "types.h"
#include "process.h"

/* Scheduling policy constants */
#define	SCHED_RR	0		/* round-robin scheduling	*/
#define	SCHED_PRIO	1		/* priority scheduling		*/

/* Default time quantum in ticks */
#define	QUANTUM		100		/* default time quantum		*/

/* Scheduler global variables */
extern	uint32_t	schedpolicy;	/* current scheduling policy	*/
extern	uint32_t	defquantum;	/* default time quantum		*/
extern	uint32_t	preempt;	/* preemption counter		*/
extern	uint32_t	aging_thresh;	/* threshold for priority aging	*/
extern	uint8_t		aging_enable;	/* 1 if aging is enabled	*/

/* Scheduler functions */
extern	void		schedinit(uint32_t policy, uint32_t quantum);
extern	void		resched(void);
extern	void		sched_tick(void);
extern	void		yield(void);
extern	void		ctxsw(struct context *old, struct context *new);

/* Aging support */
extern	void		check_aging(void);
extern	void		boost_aging(int32_t pid);

/* Utility functions */
extern	void		printschedstats(void);

#endif

