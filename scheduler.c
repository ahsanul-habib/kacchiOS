/* scheduler.c - resched, sched_tick, and context switching */

#include "scheduler.h"
#include "process.h"
#include "serial.h"
#include "string.h"

/* Scheduler global variables */
uint32_t	schedpolicy = SCHED_PRIO;	/* scheduling policy	*/
uint32_t	defquantum = QUANTUM;		/* default quantum	*/
uint32_t	preempt = 0;			/* preemption counter	*/
uint32_t	aging_thresh = 100;		/* aging threshold	*/
uint8_t		aging_enable = 1;		/* aging enabled flag	*/

/* Statistics */
static uint32_t	ctxsw_count = 0;		/* context switches	*/
static uint32_t	total_ticks = 0;		/* total ticks		*/
static uint32_t	aging_boosts = 0;		/* aging boosts		*/
static uint32_t	preemption_count = 0;		/* preemptions		*/

/*------------------------------------------------------------------------
 * schedinit  -  initialize the scheduler
 *------------------------------------------------------------------------
 */
void	schedinit(
	  uint32_t	policy,		/* scheduling policy		*/
	  uint32_t	quantum		/* default time quantum		*/
	)
{
	schedpolicy = policy;
	defquantum = quantum;
	preempt = quantum;
	aging_thresh = 100;
	aging_enable = 1;

	/* Reset statistics */
	ctxsw_count = 0;
	total_ticks = 0;
	aging_boosts = 0;
	preemption_count = 0;

	serial_puts("[SCHEDULER] Scheduler initialized\n");
	serial_puts("[SCHEDULER] Policy: ");
	if (policy == SCHED_RR) {
		serial_puts("Round-Robin\n");
	} else {
		serial_puts("Priority\n");
	}
	serial_puts("[SCHEDULER] Quantum: ");
	serial_put_dec(quantum);
	serial_puts(" ticks\n");
}

/*------------------------------------------------------------------------
 * resched  -  reschedule the processor
 *------------------------------------------------------------------------
 */
void	resched(void)
{
	int32_t	oldpid;			/* old process ID		*/
	int32_t	newpid;			/* new process ID		*/
	struct	procent	*oldptr;	/* pointer to old process	*/
	struct	procent	*newptr;	/* pointer to new process	*/

	/* Save old process info */
	oldpid = currpid;
	oldptr = (oldpid >= 0) ? &proctab[oldpid] : NULL;

	/* If current process is running, make it ready */
	if (oldptr != NULL && oldptr->prstate == PR_CURR) {
		oldptr->prstate = PR_READY;
		enqueue(oldpid);
	}

	/* Get next process from ready queue */
	newpid = dequeue();

	if (newpid == -1) {
		serial_puts("[SCHEDULER] No process to run\n");
		currpid = -1;
		return;
	}

	newptr = &proctab[newpid];

	/* Set new process as current */
	newptr->prstate = PR_CURR;
	currpid = newpid;

	/* Reset preemption counter */
	preempt = newptr->prquantum;

	/* Perform context switch */
	if (oldptr != NULL && oldpid != newpid) {
		ctxsw(&oldptr->prctx, &newptr->prctx);
		ctxsw_count++;
	}

	serial_puts("[SCHEDULER] Running: ");
	serial_puts(newptr->prname);
	serial_puts(" (PID ");
	serial_put_dec(newpid);
	serial_puts(")\n");
}

/*------------------------------------------------------------------------
 * sched_tick  -  handle a timer tick for scheduling
 *------------------------------------------------------------------------
 */
void	sched_tick(void)
{
	struct	procent	*prptr;

	total_ticks++;

	/* No current process */
	if (currpid < 0 || currpid >= NPROC) {
		resched();
		return;
	}

	prptr = &proctab[currpid];

	/* Update CPU time for current process */
	prptr->prcputime++;

	/* Check if process has finished required time */
	if (prptr->prreqtime > 0 && prptr->prcputime >= prptr->prreqtime) {
		serial_puts("[SCHEDULER] Process ");
		serial_puts(prptr->prname);
		serial_puts(" completed (");
		serial_put_dec(prptr->prcputime);
		serial_puts(" ticks)\n");

		kill(currpid);
		resched();
		return;
	}

	/* Decrement preemption counter */
	if (preempt > 0) {
		preempt--;
	}

	/* Time quantum expired - preempt */
	if (preempt == 0) {
		preemption_count++;
		resched();
		return;
	}

	/* Check for aging periodically */
	if (aging_enable && (total_ticks % 50) == 0) {
		check_aging();
	}
}

/*------------------------------------------------------------------------
 * yield  -  voluntarily relinquish the CPU
 *------------------------------------------------------------------------
 */
void	yield(void)
{
	serial_puts("[SCHEDULER] Process yielded\n");
	resched();
}

/*------------------------------------------------------------------------
 * ctxsw  -  context switch between processes
 *------------------------------------------------------------------------
 */
void	ctxsw(
	  struct context *old,	/* old process context		*/
	  struct context *new	/* new process context		*/
	)
{
	/* In a real x86 OS, this would save and restore registers:
	 *
	 * asm volatile (
	 *     "mov %%eax, %0\n"
	 *     "mov %%ebx, %1\n"
	 *     ... save all registers to *old
	 *     "mov %2, %%eax\n"
	 *     "mov %3, %%ebx\n"
	 *     ... restore all registers from *new
	 *     : : "m"(old->eax), "m"(old->ebx), ...
	 * );
	 *
	 * For this educational baremetal OS, context switch is
	 * simulated through function calls. Real implementation
	 * would require assembly code to save/restore all CPU
	 * registers and perform stack switching.
	 */

	/* Mark that context has been saved/restored */
	if (old != NULL && new != NULL) {
		/* Simulate context switch */
	}
}

/*------------------------------------------------------------------------
 * check_aging  -  check for processes that need priority boost
 *------------------------------------------------------------------------
 */
void	check_aging(void)
{
	int32_t	i;
	struct	procent	*prptr;

	if (!aging_enable) {
		return;
	}

	for (i = 0; i < NPROC; i++) {
		prptr = &proctab[i];

		/* Only age ready processes */
		if (prptr->prstate != PR_READY) {
			continue;
		}

		/* Increment age */
		prptr->prage++;

		/* Boost priority if threshold exceeded */
		if (prptr->prage >= aging_thresh) {
			if (prptr->prprio < MAXPRIO) {
				serial_puts("[AGING] Boosting PID ");
				serial_put_dec(i);
				serial_puts(" (age=");
				serial_put_dec(prptr->prage);
				serial_puts(")\n");

				chprio(i, prptr->prprio + 1);
				prptr->prage = 0;
				aging_boosts++;
			}
		}
	}
}

/*------------------------------------------------------------------------
 * boost_aging  -  manually boost a process priority due to aging
 *------------------------------------------------------------------------
 */
void	boost_aging(
	  int32_t	pid		/* process ID			*/
	)
{
	struct	procent	*prptr;

	if (pid < 0 || pid >= NPROC) {
		return;
	}

	prptr = &proctab[pid];

	if (prptr->prstate == PR_FREE) {
		return;
	}

	if (prptr->prprio < MAXPRIO) {
		chprio(pid, prptr->prprio + 1);
		prptr->prage = 0;
	}
}

/*------------------------------------------------------------------------
 * printschedstats  -  print scheduler statistics
 *------------------------------------------------------------------------
 */
void	printschedstats(void)
{
	serial_puts("\n=== Scheduler Statistics ===\n");
	serial_puts("Policy:          ");
	if (schedpolicy == SCHED_RR) {
		serial_puts("Round-Robin\n");
	} else {
		serial_puts("Priority\n");
	}

	serial_puts("Total Ticks:     ");
	serial_put_dec(total_ticks);
	serial_puts("\n");

	serial_puts("Context Switches:");
	serial_put_dec(ctxsw_count);
	serial_puts("\n");

	serial_puts("Preemptions:     ");
	serial_put_dec(preemption_count);
	serial_puts("\n");

	serial_puts("Aging Boosts:    ");
	serial_put_dec(aging_boosts);
	serial_puts("\n");

	serial_puts("Quantum:         ");
	serial_put_dec(defquantum);
	serial_puts(" ticks\n");

	serial_puts("Aging:           ");
	if (aging_enable) {
		serial_puts("Enabled (threshold=");
		serial_put_dec(aging_thresh);
		serial_puts(")\n");
	} else {
		serial_puts("Disabled\n");
	}

	serial_puts("===========================\n\n");
}

