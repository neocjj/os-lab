#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"
#include "procinfo.h"//?maybe need
#include "systime.h"  // systime
extern int current_sched_algo; 
uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0;  // not reached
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

  if(t == SBRK_EAGER || n < 0) {
    if(growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if(addr + n < addr)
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
  if(n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while(ticks - ticks0 < n){
    if(killed(myproc())){
      release(&tickslock);
      return -1;
    }
    sleep(&ticks, &tickslock);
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

//getprocinfo
uint64 sys_getprocinfo(void)
{
uint64 addr;
argaddr(0, &addr);
struct procinfo info;
struct proc *p = myproc();
info.pid = p->pid;
info.ppid = p->parent ? p->parent->pid : 0;
info.state = p->state;
info.sz = p->sz;
safestrcpy(info.name, p->name, sizeof(info.name));if(copyout(p->pagetable, addr, (char *)&info, sizeof(info)) < 0)
return -1;
return 0;
}

//getsystime
uint64
sys_getsystime(void)
{
    uint64 addr;
    struct systime st;

    
    argaddr(0, &addr);

    /* 读 ticks 时要加锁以保证一致性 */
    acquire(&tickslock);
    st.ticks = ticks;
    st.uptime = ticks / 100;   // 题目假设 100 ticks = 1 秒
    release(&tickslock);

    if(copyout(myproc()->pagetable, addr, (char *)&st, sizeof(st)) < 0)
        return -1;

    return 0;
}

//procpriority
uint64
sys_setpriority(void)
{
    int pid, priority;
    struct proc *p;
    struct proc *cur = myproc();

    argint(0, &pid);
    argint(1, &priority);

    if (priority < 0|| priority > 31) // 添加上限检查
        return -1;

    for (p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);
        if (p->state != UNUSED && p->pid == pid) {
            if (p == cur || cur->pid == 1) {
                p->priority = priority;
                p->age_counter = 0;  // 重置老化计数器
                release(&p->lock);
                return 0;
            } else {
                release(&p->lock);
                return -1;
            }
        }
        release(&p->lock);
    }

    return -1;
}
// sysproc.c - 添加设置时间片的系统调用
uint64
sys_set_timeslice(void)
{
    int pid, quantum;
    struct proc *p;
    struct proc *cur = myproc();

    argint(0, &pid);
    argint(1, &quantum);

    if (quantum < 1 || quantum > 100)
        return -1;

    for (p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);
        if (p->state != UNUSED && p->pid == pid) {
            if (p == cur || cur->pid == 1) {
                p->time_quantum = quantum;
                p->time_slice = quantum; // 立即生效
                release(&p->lock);
                return 0;
            } else {
                release(&p->lock);
                return -1;
            }
        }
        release(&p->lock);
    }

    return -1;
}
uint64
sys_setscheduler(void)
{
  int algo;
  
  argint(0, &algo);
  
  // 检查算法编号是否有效
  if(algo < SCHED_FCFS || algo > SCHED_MLFQ) {
    return -1;
  }
  
  current_sched_algo = algo;
  return 0;
}
uint64
sys_calculate_metrics(void)
{
  calculate_performance_metrics();
  return 0;
}