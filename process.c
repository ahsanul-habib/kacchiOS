/* process.c - process management routines */

#include "process.h"
#include "memory.h"
#include "string.h"
#include "serial.h"

/* Process table */
struct	procent	proctab[NPROC];

/* Process counts and IDs */
int32_t	prcount = 0;		/* number of active processes	*/
int32_t	currpid = 0;		/* ID of currently running process */
static	int32_t	nextpid = 1;	/* next available PID		*/

/* Ready queue implemented as linked list using array indices */
int32_t	qhead = -1;		/* head of ready queue		*/
int32_t	qtail = -1;		/* tail of ready queue		*/
int32_t	queuetab[NPROC];	/* next process in queue	*/

/*------------------------------------------------------------------------
 * prcinit  -  initialize the process manager
 *------------------------------------------------------------------------
 */
void	prcinit(void)
{
	int32_t	i;

	
	/* Initialize all process table entries to free */
	for (i = 0; i < NPROC; i++) {
		proctab[i].prstate = PR_FREE;
		proctab[i].prprio = 0;
		proctab[i].prname[0] = '\0';
		proctab[i].prstkbase = 0;
		proctab[i].prstklen = 0;
		proctab[i].prstkptr = 0;
		proctab[i].prcputime = 0;
		proctab[i].prreqtime = 0;
		proctab[i].prwaittime = 0;
		proctab[i].prage = 0;
		proctab[i].prquantum = 100;	/* default quantum */
		queuetab[i] = -1;
	}

	prcount = 0;
	currpid = 0;
	nextpid = 1;
	qhead = -1;
	qtail = -1;

	serial_puts("[PROCESS] Process manager initialized\n");
	serial_puts("[PROCESS] Max processes: ");
	serial_put_dec(NPROC);
	serial_puts("\n");
}

/*------------------------------------------------------------------------
 * create  -  create a process to start running a function
 *------------------------------------------------------------------------
 */
int32_t	create(
	  char		*name,		/* name of process		*/
	  int32_t	(*func)(void),	/* function to execute		*/
	  uint32_t	ssize,		/* stack size in bytes		*/
	  uint16_t	prio,		/* process priority		*/
	  uint32_t	reqtime		/* required time to complete	*/
	)
{
	int32_t	pid;			/* process ID			*/
	struct	procent	*prptr;		/* pointer to proc. table entry	*/
	char	*saddr;			/* stack address		*/

	/* Find a free slot in process table */
	for (pid = 0; pid < NPROC; pid++) {
		if (proctab[pid].prstate == PR_FREE) {
			break;
		}
	}

	if (pid >= NPROC) {
		serial_puts("[PROCESS] Process table full\n");
		return -1;
	}

	/* Allocate stack */
	saddr = (char *)getstk(ssize);
	if (saddr == (char *)NULL) {
		serial_puts("[PROCESS] Cannot allocate stack\n");
		return -1;
	}

	prptr = &proctab[pid];
	prcount++;

	/* Initialize process table entry */
	prptr->prstate = PR_READY;
	prptr->prprio = prio;

	/* Copy name */
	int32_t i;
	for (i = 0; i < PNMLEN - 1 && name[i] != '\0'; i++) {
		prptr->prname[i] = name[i];
	}
	prptr->prname[i] = '\0';

	/* Initialize stack */
	prptr->prstkbase = (uint32_t)saddr;
	prptr->prstklen = ssize;
	prptr->prstkptr = (uint32_t)(saddr - 16); /* Stack grows down */

	/* Initialize CPU context */
	prptr->prctx.eip = (uint32_t)func;
	prptr->prctx.esp = prptr->prstkptr;
	prptr->prctx.ebp = prptr->prstkptr;
	prptr->prctx.eflags = 0x202;	/* Interrupts enabled */

	/* Initialize scheduling info */
	prptr->prcputime = 0;
	prptr->prreqtime = reqtime;
	prptr->prwaittime = 0;
	prptr->prage = 0;
	prptr->prquantum = 100;

	/* Add to ready queue */
	enqueue(pid);

	serial_puts("[PROCESS] Created '");
	serial_puts(prptr->prname);
	serial_puts("' (PID ");
	serial_put_dec(pid);
	serial_puts(", Pri ");
	serial_put_dec(prio);
	serial_puts(")\n");

	return pid;
}

/*------------------------------------------------------------------------
 * kill  -  terminate a process and remove it from the system
 *------------------------------------------------------------------------
 */
int32_t	kill(
	  int32_t	pid		/* ID of process to kill	*/
	)
{
	struct	procent	*prptr;		/* pointer to proc. table entry	*/

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE) {
		return -1;
	}

	serial_puts("[PROCESS] Killing '");
	serial_puts(prptr->prname);
	serial_puts("' (PID ");
	serial_put_dec(pid);
	serial_puts(")\n");

	/* Free stack */
	freestk((void *)prptr->prstkbase, prptr->prstklen);

	/* Remove from ready queue if present */
	if (prptr->prstate == PR_READY) {
		/* Remove from queue */
		int32_t prev = -1;
		int32_t curr = qhead;
		while (curr != -1) {
			if (curr == pid) {
				if (prev == -1) {
					qhead = queuetab[curr];
					if (qhead == -1) {
						qtail = -1;
					}
				} else {
					queuetab[prev] = queuetab[curr];
					if (queuetab[curr] == -1) {
						qtail = prev;
					}
				}
				break;
			}
			prev = curr;
			curr = queuetab[curr];
		}
	}

	/* Mark as terminated then free */
	prptr->prstate = PR_TERM;
	prptr->prstate = PR_FREE;

	prcount--;

	/* If killing current process, clear it */
	if (currpid == pid) {
		currpid = -1;
	}

	return 0;
}

/*------------------------------------------------------------------------
 * exit  -  cause the calling process to exit
 *------------------------------------------------------------------------
 */
void	exit(
	  int32_t	code		/* exit code			*/
	)
{
	serial_puts("[PROCESS] Process exit with code ");
	serial_put_dec(code);
	serial_puts("\n");

	kill(currpid);
}

/*------------------------------------------------------------------------
 * ready  -  make a process eligible for CPU service
 *------------------------------------------------------------------------
 */
int32_t	ready(
	  int32_t	pid		/* ID of process to make ready	*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE || prptr->prstate == PR_READY) {
		return -1;
	}

	prptr->prstate = PR_READY;
	enqueue(pid);

	return pid;
}

/*------------------------------------------------------------------------
 * suspend  -  suspend a process, placing it in hibernation
 *------------------------------------------------------------------------
 */
int32_t	suspend(
	  int32_t	pid		/* ID of process to suspend	*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE) {
		return -1;
	}

	if (prptr->prstate == PR_CURR) {
		prptr->prstate = PR_SUSP;
		/* Would call resched here in full system */
		return pid;
	}

	if (prptr->prstate == PR_READY) {
		/* Remove from ready queue */
		int32_t prev = -1;
		int32_t curr = qhead;
		while (curr != -1) {
			if (curr == pid) {
				if (prev == -1) {
					qhead = queuetab[curr];
				} else {
					queuetab[prev] = queuetab[curr];
				}
				if (queuetab[curr] == -1) {
					qtail = prev;
				}
				break;
			}
			prev = curr;
			curr = queuetab[curr];
		}
		queuetab[pid] = -1;
	}

	prptr->prstate = PR_SUSP;
	return pid;
}

/*------------------------------------------------------------------------
 * resume  -  unsuspend a process, making it ready
 *------------------------------------------------------------------------
 */
int32_t	resume(
	  int32_t	pid		/* ID of process to resume	*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];

	if (prptr->prstate != PR_SUSP) {
		return -1;
	}

	return ready(pid);
}

/*------------------------------------------------------------------------
 * getpid  -  get the process ID of the currently executing process
 *------------------------------------------------------------------------
 */
int32_t	getpid(void)
{
	return currpid;
}

/*------------------------------------------------------------------------
 * getprio  -  return the priority of a process
 *------------------------------------------------------------------------
 */
int32_t	getprio(
	  int32_t	pid		/* process ID			*/
	)
{
	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	if (proctab[pid].prstate == PR_FREE) {
		return -1;
	}

	return proctab[pid].prprio;
}

/*------------------------------------------------------------------------
 * chprio  -  change the priority of a process
 *------------------------------------------------------------------------
 */
int32_t	chprio(
	  int32_t	pid,		/* process ID			*/
	  uint16_t	newprio		/* new priority			*/
	)
{
	struct	procent	*prptr;
	uint16_t	oldprio;

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE) {
		return -1;
	}

	oldprio = prptr->prprio;
	prptr->prprio = newprio;

	/* If process is ready, requeue to maintain priority order */
	if (prptr->prstate == PR_READY) {
		/* Remove from queue */
		int32_t prev = -1;
		int32_t curr = qhead;
		while (curr != -1) {
			if (curr == pid) {
				if (prev == -1) {
					qhead = queuetab[curr];
					if (qhead == -1) {
						qtail = -1;
					}
				} else {
					queuetab[prev] = queuetab[curr];
					if (queuetab[curr] == -1) {
						qtail = prev;
					}
				}
				break;
			}
			prev = curr;
			curr = queuetab[curr];
		}
		/* Re-enqueue */
		enqueue(pid);
	}

	return oldprio;
}

/*------------------------------------------------------------------------
 * enqueue  -  insert a process into the ready queue
 *------------------------------------------------------------------------
 */
int32_t	enqueue(
	  int32_t	pid		/* ID of process to enqueue	*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		return -1;
	}

	prptr = &proctab[pid];
	queuetab[pid] = -1;

	/* Empty queue */
	if (qhead == -1) {
		qhead = pid;
		qtail = pid;
		return pid;
	}

	/* Insert based on priority (higher priority first) */
	if (prptr->prprio > proctab[qhead].prprio) {
		/* Insert at head */
		queuetab[pid] = qhead;
		qhead = pid;
		return pid;
	}

	/* Find insertion point */
	int32_t curr = qhead;
	while (queuetab[curr] != -1 && 
	       proctab[queuetab[curr]].prprio >= prptr->prprio) {
		curr = queuetab[curr];
	}

	/* Insert after curr */
	queuetab[pid] = queuetab[curr];
	queuetab[curr] = pid;

	if (queuetab[pid] == -1) {
		qtail = pid;
	}

	return pid;
}

/*------------------------------------------------------------------------
 * dequeue  -  remove and return the first process from ready queue
 *------------------------------------------------------------------------
 */
int32_t	dequeue(void)
{
	int32_t	pid;

	if (qhead == -1) {
		return -1;
	}

	pid = qhead;
	qhead = queuetab[pid];
	
	if (qhead == -1) {
		qtail = -1;
	}

	queuetab[pid] = -1;

	return pid;
}

/*------------------------------------------------------------------------
 * printprocs  -  print process table
 *------------------------------------------------------------------------
 */
void	printprocs(void)
{
	int32_t	i;
	struct	procent	*prptr;
	char	*state;
	uint32_t count = 0;

	serial_puts("\n=== Process Table ===\n");
	serial_puts("PID  Name          State    Pri  CPU  Req  Progress\n");
	serial_puts("---  ------------  -------  ---  ---  ---  --------\n");

	for (i = 0; i < NPROC; i++) {
		prptr = &proctab[i];

		if (prptr->prstate == PR_FREE) {
			continue;
		}

		count++;

		/* PID */
		if (i < 10) serial_puts(" ");
		serial_put_dec(i);
		serial_puts("   ");

		/* Name */
		serial_puts(prptr->prname);
		for (uint32_t j = strlen(prptr->prname); j < 14; j++) {
			serial_puts(" ");
		}

		/* State */
		switch (prptr->prstate) {
			case PR_CURR:  state = "CURRENT"; break;
			case PR_READY: state = "READY";   break;
			case PR_SUSP:  state = "SUSP";    break;
			case PR_WAIT:  state = "WAIT";    break;
			case PR_TERM:  state = "TERM";    break;
			default:       state = "UNKNOWN"; break;
		}
		serial_puts(state);
		for (uint32_t j = strlen(state); j < 9; j++) {
			serial_puts(" ");
		}

		/* Priority */
		if (prptr->prprio < 10) serial_puts(" ");
		serial_put_dec(prptr->prprio);
		serial_puts("   ");

		/* CPU Time */
		if (prptr->prcputime < 100) serial_puts(" ");
		if (prptr->prcputime < 10) serial_puts(" ");
		serial_put_dec(prptr->prcputime);
		serial_puts("  ");

		/* Required Time and Progress */
		if (prptr->prreqtime > 0) {
			if (prptr->prreqtime < 100) serial_puts(" ");
			if (prptr->prreqtime < 10) serial_puts(" ");
			serial_put_dec(prptr->prreqtime);
			serial_puts("  ");

			if (prptr->prcputime >= prptr->prreqtime) {
				serial_puts("DONE");
			} else {
				uint32_t percent = (prptr->prcputime * 100) / 
						   prptr->prreqtime;
				if (percent < 100) serial_puts(" ");
				if (percent < 10) serial_puts(" ");
				serial_put_dec(percent);
				serial_puts("%");
			}
		} else {
			serial_puts("  -   -");
		}

		serial_puts("\n");
	}

	serial_puts("---\n");
	serial_puts("Total: ");
	serial_put_dec(count);
	serial_puts(" active\n");
	serial_puts("====================\n\n");
}

/*------------------------------------------------------------------------
 * printpid  -  print process information for a specific PID
 *------------------------------------------------------------------------
 */
void	printpid(
	  int32_t	pid		/* process ID			*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		serial_puts("Invalid PID\n");
		return;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE) {
		serial_puts("Process not found\n");
		return;
	}

	serial_puts("\n=== Process Information ===\n");
	serial_puts("PID:          "); serial_put_dec(pid); serial_puts("\n");
	serial_puts("Name:         "); serial_puts(prptr->prname); serial_puts("\n");
	serial_puts("Priority:     "); serial_put_dec(prptr->prprio); serial_puts("\n");
	serial_puts("State:        ");
	switch (prptr->prstate) {
		case PR_CURR:  serial_puts("CURRENT\n"); break;
		case PR_READY: serial_puts("READY\n"); break;
		case PR_SUSP:  serial_puts("SUSPENDED\n"); break;
		case PR_WAIT:  serial_puts("WAITING\n"); break;
		case PR_TERM:  serial_puts("TERMINATED\n"); break;
		default:       serial_puts("UNKNOWN\n"); break;
	}
	serial_puts("Stack Base:   0x"); serial_put_hex(prptr->prstkbase); serial_puts("\n");
	serial_puts("Stack Size:   "); serial_put_dec(prptr->prstklen); serial_puts(" bytes\n");
	serial_puts("CPU Time:     "); serial_put_dec(prptr->prcputime); serial_puts("\n");
	serial_puts("Req Time:     "); serial_put_dec(prptr->prreqtime); serial_puts("\n");
	serial_puts("Wait Time:    "); serial_put_dec(prptr->prwaittime); serial_puts("\n");
	serial_puts("Age:          "); serial_put_dec(prptr->prage); serial_puts("\n");
	serial_puts("Quantum:      "); serial_put_dec(prptr->prquantum); serial_puts("\n");
	serial_puts("==========================\n\n");
}

