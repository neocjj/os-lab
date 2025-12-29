#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "spinlock.h"
#include "proc.h"
#include "defs.h"
void calculate_performance_metrics(void);
#define MAX_PROCESSES NPROC
#define AGING_THRESHOLD 50
#define SCHED_FCFS   0
#define SCHED_RR     1
#define SCHED_MLFQ   2

int current_sched_algo = SCHED_FCFS;  // 默认 FCFS
struct cpu cpus[NCPU];

struct proc proc[NPROC];

struct proc *initproc;

int nextpid = 1;
struct spinlock pid_lock;

extern void forkret(void);
static void freeproc(struct proc *p);

extern char trampoline[]; // trampoline.S

// helps ensure that wakeups of wait()ing
// parents are not lost. helps obey the
// memory model when using p->parent.
// must be acquired before any p->lock.

struct spinlock wait_lock;
//时间片
typedef struct {
  struct proc* queue[MAX_PROCESSES];
  int front;
  int rear;
  int time_quantum; // 默认时间片大小
} RoundRobinQueue;

// 全局轮转队列
RoundRobinQueue rr_queue;
// 初始化轮转队列==================================================================
void
init_rr_queue(void)
{
  rr_queue.front = 0;
  rr_queue.rear = 0;
  rr_queue.time_quantum = 5; // 默认时间片大小为5个ticks
}

// 判断队列是否为空
int
is_queue_empty(RoundRobinQueue* rq)
{
  return rq->front == rq->rear;
}

// 判断队列是否已满
int
is_queue_full(RoundRobinQueue* rq)
{
  return (rq->rear + 1) % MAX_PROCESSES == rq->front;
}

// 入队操作
void
enqueue(RoundRobinQueue* rq, struct proc* p)
{
  if(is_queue_full(rq)) {
    // 队列满时，简单返回或扩展队列
    return;
  }
  rq->queue[rq->rear] = p;
  rq->rear = (rq->rear + 1) % MAX_PROCESSES;
}

// 出队操作
struct proc*
dequeue(RoundRobinQueue* rq)
{
  struct proc* p;
  
  if(is_queue_empty(rq)) {
    return 0;
  }
  
  p = rq->queue[rq->front];
  rq->front = (rq->front + 1) % MAX_PROCESSES;
  return p;
}

// 获取队列长度
int
queue_length(RoundRobinQueue* rq)
{
  return (rq->rear - rq->front + MAX_PROCESSES) % MAX_PROCESSES;
}
//================================FCFS=================================
//优先级老化机制：防止低优先级进程饿死
// 简单的 FCFS 调度器（先来先服务）
struct proc*
scheduler_fcfs(void)
{
  struct proc *p;
  struct proc *selected = 0;
  uint64 earliest_time = ~0;  // 最大的时间值

  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->state == RUNNABLE) {
      // 选择创建时间最早的进程
      if(p->ctime < earliest_time) {
        if(selected != 0) {
          release(&selected->lock);
        }
        earliest_time = p->ctime;
        selected = p;
        continue; // 保持选中进程的锁
      }
    }
    release(&p->lock);
  }

  return selected;
}
void
aging_priority(struct proc *p)
{
  if(p->state == RUNNABLE) {
    p->age_counter++;
    // 每经过一定时间（比如50个调度周期），提升低优先级进程
    if(p->age_counter > 50 && p->priority > 0) {
      p->priority--;
      p->age_counter = 0;  // 重置计数器
      // printf("PID %d priority increased to %d\n", p->pid, p->priority);
    }
  }
}
struct proc*
pick_priority_proc(void)
{
  struct proc *p;
  struct proc *selected = 0;
  int highest_priority = 32; // 初始化为最低优先级（数值越大优先级越低）

  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->state == RUNNABLE) {
      // 应用老化机制
      aging_priority(p);
      
      // 选择优先级最高的进程（数值最小的）
      if(p->priority < highest_priority) {
        if(selected != 0) {
          release(&selected->lock);
        }
        highest_priority = p->priority;
        selected = p;
        continue; // 保持选中进程的锁
      }
    }
    release(&p->lock);
  }

  return selected;
}
//根据优先级计算时间片大小=======================================
int
calculate_time_quantum(int priority)
{
  // 高优先级进程获得更小的时间片，低优先级获得更大的时间片
  // 这样可以保证响应性同时兼顾公平性
  if(priority < 8) {
    return 2;  // 高优先级：小时间片，快速响应
  } else if(priority < 16) {
    return 5;  // 中优先级：中等时间片
  } else {
    return 8;  // 低优先级：大时间片
  }
}
//===================================RR============================
// 时间片轮转调度器
struct proc*
scheduler_round_robin(void)
{
  struct proc *p;
  static int tick_count = 0;
  
  tick_count++;
  
  // 每10个tick重新填充队列一次，避免队列过时
  if(tick_count % 10 == 0 || is_queue_empty(&rr_queue)) {
    // 清空队列（简单重置指针）
    rr_queue.front = rr_queue.rear = 0;
    
    // 将所有RUNNABLE进程加入队列
    for(p = proc; p < &proc[NPROC]; p++) {
      acquire(&p->lock);
      if(p->state == RUNNABLE) {
        // 应用老化机制
        aging_priority(p);
        
        // 设置时间片
        p->time_quantum = calculate_time_quantum(p->priority);
        p->time_slice = p->time_quantum;
        
        enqueue(&rr_queue, p);
      }
      release(&p->lock);
    }
  }
  
  // 从队列中取出下一个进程
  p = dequeue(&rr_queue);
  if(p != 0) {
    acquire(&p->lock);
    // 检查进程是否仍然可运行
    if(p->state != RUNNABLE) {
      release(&p->lock);
      return 0;
    }
    // 保持锁，返回给调度器
  }
  
  return p;
}

//混合优先选择
// 混合调度器：结合优先级和时间片
struct proc*
scheduler_hybrid(void)
{
  struct proc *p;
  
  // 首先尝试优先级调度
  p = pick_priority_proc();
  if(p != 0) {
    // 为选中的进程设置时间片
    p->time_quantum = calculate_time_quantum(p->priority);
    p->time_slice = p->time_quantum;
    return p;
  }
  
  // 如果没有找到优先级合适的进程，使用时间片轮转
  return scheduler_round_robin();
}
typedef struct {
  RoundRobinQueue high_priority;   // 系统进程队列
  RoundRobinQueue medium_priority; // 交互进程队列
  RoundRobinQueue low_priority;    // 批处理进程队列
} MultiLevelQueue;

MultiLevelQueue mlq;

// 初始化单层队列（复用你已有 init_rr_queue，但为单个队列）
static void
init_single_rr(RoundRobinQueue *rq)
{
  rq->front = 0;
  rq->rear = 0;
  rq->time_quantum = 5;
}

// 初始化多级队列
void
init_mlq(void)
{
  init_single_rr(&mlq.high_priority);
  init_single_rr(&mlq.medium_priority);
  init_single_rr(&mlq.low_priority);
}

// 返回 priority 应该落在哪一层：0 high, 1 medium, 2 low
static int
priority_to_level(int priority)
{
  if(priority < 8) return 0;
  if(priority < 16) return 1;
  return 2;
}

// 包装 enqueue：按层号 enqueue
static void
mlq_enqueue_level(int level, struct proc *p)
{
  if(level == 0) enqueue(&mlq.high_priority, p);
  else if(level == 1) enqueue(&mlq.medium_priority, p);
  else enqueue(&mlq.low_priority, p);
}

// 按层号 dequeue（不持锁），返回 proc* 或 0
static struct proc*
mlq_dequeue_level(int level)
{
  if(level == 0) return dequeue(&mlq.high_priority);
  else if(level == 1) return dequeue(&mlq.medium_priority);
  else return dequeue(&mlq.low_priority);
}

// 检查是否所有层都空
static int
mlq_all_empty(void)
{
  return is_queue_empty(&mlq.high_priority)
      && is_queue_empty(&mlq.medium_priority)
      && is_queue_empty(&mlq.low_priority);
}
static void
scan_and_fill_mlq(void)
{
  struct proc *p;
  // 清空所有队列（通过重置指针）
  mlq.high_priority.front = mlq.high_priority.rear = 0;
  mlq.medium_priority.front = mlq.medium_priority.rear = 0;
  mlq.low_priority.front = mlq.low_priority.rear = 0;

  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->state == RUNNABLE) {
      // 老化
      p->age_counter++;
      if(p->age_counter > AGING_THRESHOLD && p->priority > 0) {
        p->priority--;
        p->age_counter = 0;
        // optional: print debug
        // printf("PID %d aged -> priority %d\n", p->pid, p->priority);
      }

      // 重新计算时间片与时间量
      p->time_quantum = calculate_time_quantum(p->priority);
      p->time_slice = p->time_quantum;

      // 根据 priority 放入对应层
      int level = priority_to_level(p->priority);
      // 放入队列（队列操作不需要持有 p->lock，但此处我们仍持锁以免状态变化）
      mlq_enqueue_level(level, p);
    }
    release(&p->lock);
  }
}

// 从最高层依次尝试出队并返回下一个可运行进程（返回时持有 p->lock）
static struct proc*
mlq_pick_next(void)
{
  struct proc *p = 0;
  int tries = 0;

  // 尝试高优先级队列 -> 中 -> 低
  for(int level = 0; level <= 2; level++) {
    // 多次尝试直到找到能运行的进程或队列空
    while(!is_queue_empty(
          (level==0? &mlq.high_priority : (level==1? &mlq.medium_priority : &mlq.low_priority))
          )) {
      p = mlq_dequeue_level(level);
      if(p == 0) break;
      // 在将 p 交出之前再次获取 p->lock，检查状态
      acquire(&p->lock);
      if(p->state == RUNNABLE) {
        // 找到了合适进程，返回并保持 p->lock（上层 scheduler 负责 release）
        return p;
      } else {
        // 不可运行 -> 释放并继续找
        release(&p->lock);
        p = 0;
      }
      // 防止死循环
      if(++tries > NPROC*2) break;
    }
  }
  return 0;
}
//======================================MLQ============================================
// 主调度函数：多级队列调度器，返回要运行的进程（持有 p->lock）
struct proc*
scheduler_mlq(void)
{
  static int tick_count = 0;
  tick_count++;

  // 每 10 tick 或者所有队列空 时重新扫描并填充
  if(tick_count % 10 == 0 || mlq_all_empty()) {
    scan_and_fill_mlq();
  }
struct proc *p = mlq_pick_next();
  if(p && p->state == RUNNABLE) {
    return p;
  }
  // 尝试取出下一个进程（返回时已持锁）
  return mlq_pick_next();
}
// Allocate a page for each process's kernel stack.
// Map it high in memory, followed by an invalid
// guard page.
void
proc_mapstacks(pagetable_t kpgtbl)
{
  struct proc *p;
  
  for(p = proc; p < &proc[NPROC]; p++) {
    char *pa = kalloc();
    if(pa == 0)
      panic("kalloc");
    uint64 va = KSTACK((int) (p - proc));
    kvmmap(kpgtbl, va, (uint64)pa, PGSIZE, PTE_R | PTE_W);
  }
}

// initialize the proc table.
void
procinit(void)
{
  struct proc *p;
  
  initlock(&pid_lock, "nextpid");
  initlock(&wait_lock, "wait_lock");
  for(p = proc; p < &proc[NPROC]; p++) {
      initlock(&p->lock, "proc");
      p->state = UNUSED;
      p->kstack = KSTACK((int) (p - proc));
  }
   init_mlq();
}

// Must be called with interrupts disabled,
// to prevent race with process being moved
// to a different CPU.
int
cpuid()
{
  int id = r_tp();
  return id;
}

// Return this CPU's cpu struct.
// Interrupts must be disabled.
struct cpu*
mycpu(void)
{
  int id = cpuid();
  struct cpu *c = &cpus[id];
  return c;
}

// Return the current struct proc *, or zero if none.
struct proc*
myproc(void)
{
  push_off();
  struct cpu *c = mycpu();
  struct proc *p = c->proc;
  pop_off();
  return p;
}

int
allocpid()
{
  int pid;
  
  acquire(&pid_lock);
  pid = nextpid;
  nextpid = nextpid + 1;
  release(&pid_lock);

  return pid;
}
//=================================allocation====================
// Look in the process table for an UNUSED proc.
// If found, initialize state required to run in the kernel,
// and return with p->lock held.
// If there are no free procs, or a memory allocation fails, return 0.
static struct proc*
allocproc(void)
{
 

  struct proc *p;
 

  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->state == UNUSED) {
      goto found;
    } else {
      release(&p->lock);
    }
  }
  return 0;

found:
  p->pid = allocpid();
  p->state = USED;
  p->ctime = ticks;  // 记录创建时间=========================
  p->start_time = -1;
  p->completion_time = 0;
  p->response_time = 0;
  p->waiting_time = 0;
  p->turnaround_time = 0;//time
  p->rtime = 0;  // 初始化运行时间
  // Allocate a trapframe page.
  if((p->trapframe = (struct trapframe *)kalloc()) == 0){
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // An empty user page table.
  p->pagetable = proc_pagetable(p);
  if(p->pagetable == 0){
    freeproc(p);
    release(&p->lock);
    return 0;
  }

  // Set up new context to start executing at forkret,
  // which returns to user space.
  memset(&p->context, 0, sizeof(p->context));
  p->context.ra = (uint64)forkret;
  p->context.sp = p->kstack + PGSIZE;
  //p->priority = 5;  // 默认优先级设为5
  p->priority = 15;        // 默认优先级设为15（中等优先级）
  p->age_counter = 0;      // 初始化老化计数器
  p->time_slice = 0;             // 初始时间片
  p->time_quantum = 5;           // 默认时间片大小

  return p;
}

// free a proc structure and the data hanging from it,
// including user pages.
// p->lock must be held.
static void
freeproc(struct proc *p)
{
  if(p->trapframe)
    kfree((void*)p->trapframe);
  p->trapframe = 0;
  if(p->pagetable)
    proc_freepagetable(p->pagetable, p->sz);
  p->pagetable = 0;
  p->sz = 0;
  p->pid = 0;
  p->parent = 0;
  p->name[0] = 0;
  p->chan = 0;
  p->killed = 0;
  p->xstate = 0;
  p->state = UNUSED;
}

// Create a user page table for a given process, with no user memory,
// but with trampoline and trapframe pages.
pagetable_t
proc_pagetable(struct proc *p)
{
  pagetable_t pagetable;

  // An empty page table.
  pagetable = uvmcreate();
  if(pagetable == 0)
    return 0;

  // map the trampoline code (for system call return)
  // at the highest user virtual address.
  // only the supervisor uses it, on the way
  // to/from user space, so not PTE_U.
  if(mappages(pagetable, TRAMPOLINE, PGSIZE,
              (uint64)trampoline, PTE_R | PTE_X) < 0){
    uvmfree(pagetable, 0);
    return 0;
  }

  // map the trapframe page just below the trampoline page, for
  // trampoline.S.
  if(mappages(pagetable, TRAPFRAME, PGSIZE,
              (uint64)(p->trapframe), PTE_R | PTE_W) < 0){
    uvmunmap(pagetable, TRAMPOLINE, 1, 0);
    uvmfree(pagetable, 0);
    return 0;
  }

  return pagetable;
}

// Free a process's page table, and free the
// physical memory it refers to.
void
proc_freepagetable(pagetable_t pagetable, uint64 sz)
{
  uvmunmap(pagetable, TRAMPOLINE, 1, 0);
  uvmunmap(pagetable, TRAPFRAME, 1, 0);
  uvmfree(pagetable, sz);
}

// Set up first user process.
void
userinit(void)
{
  struct proc *p;

  p = allocproc();
  initproc = p;
  
  p->cwd = namei("/");

  p->state = RUNNABLE;

  release(&p->lock);
}

// Shrink user memory by n bytes.
// Return 0 on success, -1 on failure.
int
growproc(int n)
{
  uint64 sz;
  struct proc *p = myproc();

  sz = p->sz;
  if(n > 0){
    if((sz = uvmalloc(p->pagetable, sz, sz + n, PTE_W)) == 0) {
      return -1;
    }
  } else if(n < 0){
    sz = uvmdealloc(p->pagetable, sz, sz + n);
  }
  p->sz = sz;
  return 0;
}

// Create a new process, copying the parent.
// Sets up child kernel stack to return as if from fork() system call.
int
kfork(void)
{
  int i, pid;
  struct proc *np;
  struct proc *p = myproc();

  // Allocate process.
  if((np = allocproc()) == 0){
    return -1;
  }

  // Copy user memory from parent to child.
  if(uvmcopy(p->pagetable, np->pagetable, p->sz) < 0){
    freeproc(np);
    release(&np->lock);
    return -1;
  }
  np->sz = p->sz;

  // copy saved user registers.
  *(np->trapframe) = *(p->trapframe);

  // Cause fork to return 0 in the child.
  np->trapframe->a0 = 0;

  // increment reference counts on open file descriptors.
  for(i = 0; i < NOFILE; i++)
    if(p->ofile[i])
      np->ofile[i] = filedup(p->ofile[i]);
  np->cwd = idup(p->cwd);

  safestrcpy(np->name, p->name, sizeof(p->name));

  pid = np->pid;

  release(&np->lock);

  acquire(&wait_lock);
  np->parent = p;
  release(&wait_lock);

  acquire(&np->lock);
  np->state = RUNNABLE;
  release(&np->lock);

  return pid;
}

// Pass p's abandoned children to init.
// Caller must hold wait_lock.
void
reparent(struct proc *p)
{
  struct proc *pp;

  for(pp = proc; pp < &proc[NPROC]; pp++){
    if(pp->parent == p){
      pp->parent = initproc;
      wakeup(initproc);
    }
  }
}

// Exit the current process.  Does not return.=============================================
// An exited process remains in the zombie state
// until its parent calls wait().
void
kexit(int status)
{
  struct proc *p = myproc();

  if(p == initproc)
    panic("init exiting");

  // Close all open files.
  for(int fd = 0; fd < NOFILE; fd++){
    if(p->ofile[fd]){
      struct file *f = p->ofile[fd];
      fileclose(f);
      p->ofile[fd] = 0;
    }
  }

  begin_op();
  iput(p->cwd);
  end_op();
  p->cwd = 0;

  acquire(&wait_lock);

  // Give any children to init.
  reparent(p);

  // Parent might be sleeping in wait().
  wakeup(p->parent);
  
  acquire(&p->lock);

  p->xstate = status;
  p->completion_time = ticks;//完成时间================
if(p->ctime > 0 && p->completion_time >= p->ctime) {
    p->turnaround_time = p->completion_time - p->ctime;
    p->waiting_time = p->turnaround_time - p->rtime;
  } else {
    p->turnaround_time = 0;
    p->waiting_time = 0;
  }

  if(p->ctime > 0 && ticks >= p->ctime) {
    p->turnaround_time = ticks - p->ctime;
    p->waiting_time = p->turnaround_time - p->rtime;
    
    printf("KERNEL: PID %d: wait=%d, turn=%d, resp=%d\n",
           p->pid, p->waiting_time, p->turnaround_time, p->response_time);
  }
  p->state = ZOMBIE;

  release(&wait_lock);

  // Jump into the scheduler, never to return.
  sched();
  panic("zombie exit");
  calculate_performance_metrics();
}

// Wait for a child process to exit and return its pid.
// Return -1 if this process has no children.
int
kwait(uint64 addr)
{
  struct proc *pp;
  int havekids, pid;
  struct proc *p = myproc();

  acquire(&wait_lock);

  for(;;){
    // Scan through table looking for exited children.
    havekids = 0;
    for(pp = proc; pp < &proc[NPROC]; pp++){
      if(pp->parent == p){
        // make sure the child isn't still in exit() or swtch().
        acquire(&pp->lock);

        havekids = 1;
        if(pp->state == ZOMBIE){
          // Found one.
          pid = pp->pid;
          if(addr != 0 && copyout(p->pagetable, addr, (char *)&pp->xstate,
                                  sizeof(pp->xstate)) < 0) {
            release(&pp->lock);
            release(&wait_lock);
            return -1;
          }
          freeproc(pp);
          release(&pp->lock);
          release(&wait_lock);
          return pid;
        }
        release(&pp->lock);
      }
    }

    // No point waiting if we don't have any children.
    if(!havekids || killed(p)){
      release(&wait_lock);
      return -1;
    }
    
    // Wait for a child to exit.
    sleep(p, &wait_lock);  //DOC: wait-sleep
  }
}

// Per-CPU process scheduler.
// Each CPU calls scheduler() after setting itself up.
// Scheduler never returns.  It loops, doing:
//  - choose a process to run.
//  - swtch to start running that process.
//  - eventually that process transfers control
//    via swtch back to the scheduler.
void
scheduler(void)
{
  struct proc *p;
  struct cpu *c = mycpu();

  c->proc = 0;
  for(;;){
    // The most recent process to run may have had interrupts
    // turned off; enable them to avoid a deadlock if all
    // processes are waiting. Then turn them back off
    // to avoid a possible race between an interrupt
    // and wfi.
    intr_on();
    intr_off();

    int found = 0;
    
  switch(current_sched_algo) {
      case SCHED_FCFS:
        p = scheduler_fcfs();  // 需要实现这个函数
        break;
      case SCHED_RR:
        p = scheduler_round_robin();
        break;
      case SCHED_MLFQ:
        p = scheduler_mlq();
        break;
      default:
        p = scheduler_mlq();  // 默认使用 MLFQ
        break;
    }
  if(p != 0) {
      // 找到要运行的进程，p->lock 已经被 pick_priority_proc 获取
      if(p->state == RUNNABLE) {
        // Switch to chosen process.  It is the process's job
        // to release its lock and then reacquire it
        // before jumping back to us.
        p->state = RUNNING;
        c->proc = p;
        if (p->start_time == -1) {
    p->start_time = ticks;
    p->response_time = p->start_time - p->ctime;  // 如果没有 ctime，用 p->start_time 也行
}//time
        swtch(&c->context, &p->context);

        // Process is done running for now.
        // It should have changed its p->state before coming back.
        c->proc = 0;
        
        // 进程运行后，适当降低其优先级以防止独占CPU
        // if(p->priority < 31) {
        //   p->priority++;
        // }
        // p->age_counter = 0; // 重置老化计数器
        // 时间片处理
        if(p->time_slice > 0) {
          p->time_slice--;
        }
        
        // 如果时间片用完或者进程主动放弃CPU
        if(p->time_slice <= 0 || p->state == RUNNABLE) {
          // 进程运行后，适当降低其优先级以防止独占CPU
          if(p->priority < 31) {
            p->priority++;
          }
          p->age_counter = 0; // 重置老化计数器
          // 重置时间片，下次调度时重新计算
          p->time_slice = 0;
        }
        found = 1;
      }
      release(&p->lock);
    }
    
    if(found == 0) {
      // nothing to run; stop running on this core until an interrupt.
      asm volatile("wfi");
    }
  }
}

// Switch to scheduler.  Must hold only p->lock
// and have changed proc->state. Saves and restores
// intena because intena is a property of this
// kernel thread, not this CPU. It should
// be proc->intena and proc->noff, but that would
// break in the few places where a lock is held but
// there's no process.
void
sched(void)
{
  int intena;
  struct proc *p = myproc();

  if(!holding(&p->lock))
    panic("sched p->lock");
  if(mycpu()->noff != 1)
    panic("sched locks");
  if(p->state == RUNNING)
    panic("sched RUNNING");
  if(intr_get())
    panic("sched interruptible");

  intena = mycpu()->intena;
  swtch(&p->context, &mycpu()->context);
  mycpu()->intena = intena;
}

// Give up the CPU for one scheduling round.
void
yield(void)
{
  struct proc *p = myproc();
  acquire(&p->lock);
  p->state = RUNNABLE;
  // 重置时间片，让其他进程有机会运行
  p->time_slice = 0;
  sched();
  release(&p->lock);
}

// A fork child's very first scheduling by scheduler()
// will swtch to forkret.
void
forkret(void)
{
  extern char userret[];
  static int first = 1;
  struct proc *p = myproc();

  // Still holding p->lock from scheduler.
  release(&p->lock);

  if (first) {
    // File system initialization must be run in the context of a
    // regular process (e.g., because it calls sleep), and thus cannot
    // be run from main().
    fsinit(ROOTDEV);

    first = 0;
    // ensure other cores see first=0.
    __sync_synchronize();

    // We can invoke kexec() now that file system is initialized.
    // Put the return value (argc) of kexec into a0.
    p->trapframe->a0 = kexec("/init", (char *[]){ "/init", 0 });
    if (p->trapframe->a0 == -1) {
      panic("exec");
    }
  }

  // return to user space, mimicing usertrap()'s return.
  prepare_return();
  uint64 satp = MAKE_SATP(p->pagetable);
  uint64 trampoline_userret = TRAMPOLINE + (userret - trampoline);
  ((void (*)(uint64))trampoline_userret)(satp);
}

// Sleep on channel chan, releasing condition lock lk.
// Re-acquires lk when awakened.
void
sleep(void *chan, struct spinlock *lk)
{
  struct proc *p = myproc();
  
  // Must acquire p->lock in order to
  // change p->state and then call sched.
  // Once we hold p->lock, we can be
  // guaranteed that we won't miss any wakeup
  // (wakeup locks p->lock),
  // so it's okay to release lk.

  acquire(&p->lock);  //DOC: sleeplock1
  release(lk);

  // Go to sleep.
  p->chan = chan;
  p->state = SLEEPING;

  sched();

  // Tidy up.
  p->chan = 0;

  // Reacquire original lock.
  release(&p->lock);
  acquire(lk);
}

// Wake up all processes sleeping on channel chan.
// Caller should hold the condition lock.
void
wakeup(void *chan)
{
  struct proc *p;

  for(p = proc; p < &proc[NPROC]; p++) {
    if(p != myproc()){
      acquire(&p->lock);
      if(p->state == SLEEPING && p->chan == chan) {
        p->state = RUNNABLE;
      }
      release(&p->lock);
    }
  }
}

// Kill the process with the given pid.
// The victim won't exit until it tries to return
// to user space (see usertrap() in trap.c).
int
kkill(int pid)
{
  struct proc *p;

  for(p = proc; p < &proc[NPROC]; p++){
    acquire(&p->lock);
    if(p->pid == pid){
      p->killed = 1;
      if(p->state == SLEEPING){
        // Wake process from sleep().
        p->state = RUNNABLE;
      }
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}

void
setkilled(struct proc *p)
{
  acquire(&p->lock);
  p->killed = 1;
  release(&p->lock);
}

int
killed(struct proc *p)
{
  int k;
  
  acquire(&p->lock);
  k = p->killed;
  release(&p->lock);
  return k;
}

// Copy to either a user address, or kernel address,
// depending on usr_dst.
// Returns 0 on success, -1 on error.
int
either_copyout(int user_dst, uint64 dst, void *src, uint64 len)
{
  struct proc *p = myproc();
  if(user_dst){
    return copyout(p->pagetable, dst, src, len);
  } else {
    memmove((char *)dst, src, len);
    return 0;
  }
}

// Copy from either a user address, or kernel address,
// depending on usr_src.
// Returns 0 on success, -1 on error.
int
either_copyin(void *dst, int user_src, uint64 src, uint64 len)
{
  struct proc *p = myproc();
  if(user_src){
    return copyin(p->pagetable, dst, src, len);
  } else {
    memmove(dst, (char*)src, len);
    return 0;
  }
}

// Print a process listing to console.  For debugging.
// Runs when user types ^P on console.
// No lock to avoid wedging a stuck machine further.
void
procdump(void)
{
  static char *states[] = {
  [UNUSED]    "unused",
  [USED]      "used",
  [SLEEPING]  "sleep ",
  [RUNNABLE]  "runble",
  [RUNNING]   "run   ",
  [ZOMBIE]    "zombie"
  };
  struct proc *p;
  char *state;

  printf("\n");
  for(p = proc; p < &proc[NPROC]; p++){
    if(p->state == UNUSED)
      continue;
    if(p->state >= 0 && p->state < NELEM(states) && states[p->state])
      state = states[p->state];
    else
      state = "???";
    printf("%d %s %s", p->pid, state, p->name);
    printf("\n");
  }
}
int
set_priority(int pid, int priority)
{
  struct proc *p;
  
  if(priority < 0 || priority > 31)
    return -1;
  
  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->pid == pid) {
      p->priority = priority;
      p->age_counter = 0; // 重置老化计数器
      release(&p->lock);
      return 0;
    }
    release(&p->lock);
  }
  return -1;
}

// 获取进程优先级的系统调用实现
int
get_priority(int pid)
{
  struct proc *p;
  int priority = -1;
  
  for(p = proc; p < &proc[NPROC]; p++) {
    acquire(&p->lock);
    if(p->pid == pid) {
      priority = p->priority;
      release(&p->lock);
      return priority;
    }
    release(&p->lock);
  }
  return -1;
}

// 
void calculate_performance_metrics(void) {
    struct proc *p;
    printf("DEBUG: Entered calculate_performance_metrics()\n");

    int total_waiting = 0;
    int total_turnaround = 0;
    int total_response = 0;
    int count = 0;

    for(p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);  // 必须获取进程锁
        
        if(p->state != UNUSED) {
            // 只统计已完成的进程
            if(p->completion_time > 0) {
                printf("PID %d: waiting=%d, turnaround=%d, response=%d\n", 
                       p->pid, p->waiting_time, p->turnaround_time, p->response_time);
                
                total_waiting += p->waiting_time;
                total_turnaround += p->turnaround_time;
                total_response += p->response_time;
                count++;
            }
        }
        
        release(&p->lock);  // 必须释放进程锁
    }

    if(count > 0) {
        float avg_waiting = (float) total_waiting / count;
        float avg_turnaround = (float) total_turnaround / count;
        float avg_response = (float) total_response / count;

        printf("\n===== Performance Metrics =====\n");
        printf("Scheduler Algorithm : ");
        switch(current_sched_algo) {
            case SCHED_FCFS: printf("FCFS\n"); break;
            case SCHED_RR: printf("Round Robin\n"); break;
            case SCHED_MLFQ: printf("MLFQ\n"); break;
            default: printf("Unknown\n"); break;
        }
        printf("Total Processes      : %d\n", count);
        printf("Average Waiting Time : %.2f ticks\n", avg_waiting);
        printf("Average Turnaround   : %.2f ticks\n", avg_turnaround);
        printf("Average Response     : %.2f ticks\n", avg_response);
        printf("================================\n\n");
    } else {
        printf("No finished processes to calculate metrics.\n");
    }
}
