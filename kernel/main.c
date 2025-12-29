#include "types.h"
#include "param.h"
#include "memlayout.h"
#include "riscv.h"
#include "defs.h"

volatile static int started = 0;

// start() jumps here in supervisor mode on all CPUs.
void
main()
{
  if(cpuid() == 0){
    consoleinit();
    printfinit();
    printf("\n");
    printf("xv6 kernel is booting\n");
    printf("\n");
    printf("----------- SYSTEM INFORMATION -----------\n");
    uint64 total_mem = (uint64)PHYSTOP;
    printf("Total Memory: %ld KB\n", total_mem / 1024);
   printf("Number of CPUs: %d\n", NCPU);
    printf("Current CPU ID: %d\n", cpuid());
    
    printf("-------------------------------------------\n");
    printf("\n");
    printf("\033[1;36m");
    printf("             _     _      _     _\n\
            | |   | |    |_|   | |\n\
            | |___| |     _    | |\n\
            |  ___  |    | |   |_|\n\
            | |   | |    | |    _\n\
            |_|   |_|    |_|   |_|\n");
    printf("\n");
    printf("\033[0m");
    kinit();         // physical page allocator
    kvminit();       // create kernel page table
    kvminithart();   // turn on paging
    procinit();      // process table
    trapinit();      // trap vectors
    trapinithart();  // install kernel trap vector
    plicinit();      // set up interrupt controller
    plicinithart();  // ask PLIC for device interrupts
    binit();         // buffer cache
    iinit();         // inode table
    fileinit();      // file table
    virtio_disk_init(); // emulated hard disk
    userinit();      // first user process
    __sync_synchronize();
    started = 1;
    if(cpuid() == 0){
  uint64 end_time = r_time();
  uint64 cycles = end_time - start_time;
    uint64 us = cycles / 10; // QEMU 10MHz => 每us=10周期
    uint64 ms_int = us / 1000;
    uint64 ms_frac = us % 1000;

    printf("\033[32m[BOOT] Startup time: %lu.%03lu ms (%lu cycles)\033[0m\n",
           ms_int, ms_frac, cycles);

}
    
  } else {
    while(started == 0)
      ;
    __sync_synchronize();
    printf("hart %d starting\n", cpuid());
    kvminithart();    // turn on paging
    trapinithart();   // install kernel trap vector
    plicinithart();   // ask PLIC for device interrupts
  }

  scheduler();        
}
