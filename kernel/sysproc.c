#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"
#include "kernel/rwtest.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if (t == SBRK_EAGER || n < 0) {
    if (growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if (addr + n < addr)
      return -1;
    if (addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }
    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

uint64
sys_hello(void)
{
  struct proc *p = myproc();
  printk("Hello from %d!\n", p->pid);
  return 0;
}

uint64 
sys_trace(void) {
  int trace_sys_mask;
  argint(0, &trace_sys_mask);
  myproc()->trace_mask |= trace_sys_mask;
  return 0;
}

uint64 sys_sysinfo(void){
    struct sysinfo info;
    uint64 addr;

    argaddr(0, &addr);
  
    info.free_mem = freeup();
    info.nproc = countproc();

    if(copyout(myproc()->pagetable, myproc()->sz, addr, (char *)&info, sizeof(info)) < 0)
        return -1;
    return 0;
}

uint64 sys_rwtest_worker(void){
    int mode;
    int loops;

    argint(0, &mode);
    argint(1, &loops);
    return rwtest_worker(mode, loops);
}

uint64 sys_rwtest_getstats(void){
    struct rwtest_stats stats;
    uint64 addr;

    argaddr(0, &addr);
    if(rwtest_getstats(&stats) < 0) return -1;
    if(copyout(myproc()->pagetable, myproc()->sz, addr,
          (char *)&stats, sizeof(stats)) < 0) return -1;
    return 0;
}

uint64 sys_rwtest_reset(void){
    return rwtest_reset();
}

uint64 sys_rwtest_wait_writer(void){
    return rwtest_wait_writer();
}

uint64 sys_deadlocktest(void){
    int role;
    int mode;

    argint(0, &role);
    argint(1, &mode);
    return deadlocktest_worker(role, mode);
}

uint64 sys_vmprint(void){
    struct proc *p = myproc();

    if(p == 0 || p->pagetable == 0) return -1;
    vmprint(p->pagetable);
    return 0;
}

uint64 sys_setprio(void){
    int pid;
    int priority;

    argint(0, &pid);
    argint(1, &priority);
    if(priority < 0 || priority >= NPRIO) return -1;
    return ksetprio(pid, priority);
}

uint64 sys_getprio(void){
    int pid;

    argint(0, &pid);
    return kgetprio(pid);
}
