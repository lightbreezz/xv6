# 修改sbrk
- 不用一开始就分配页面
- 新的sbrk(n)应该只将进程的大小（myproc()->sz）增加n，然后返回旧的大小。
# lazy allocation
- 新分配一个物理页面并映射到发生错误的地址
  - pa ->  r_stval()
- 返回用户空间
- 你可以在usertrap()中查看r_scause()的返回值是否为13或15来判断该错误是否为页面错误
  - r_scause() == 13/15
- stval寄存器中保存了造成页面错误的虚拟地址，你可以通过r_stval()读取
- 参考vm.c中的uvmalloc()中的代码，那是一个sbrk()通过growproc()调用的函数。你将需要对kalloc()和mappages()进行调用
  - kalloc() 然后再 mappages()
- 使用PGROUNDDOWN(va)将出错的虚拟地址向下舍入到页面边界
- 当前uvmunmap()会导致系统panic崩溃；请修改程序保证正常运行
  - uvmummap 以及 uvmcopy 都可能，查看walk的调用
- 如果内核崩溃，请在kernel/kernel.asm中查看sepc
- 使用pgtbl lab的vmprint函数打印页表的内容
- 如果您看到错误“incomplete type proc”，请include“spinlock.h”然后是“proc.h”。
  - 而且顺序不能反过来，在pagetable以及踩过一次坑
# lazy test
- 处理sbrk()参数为负的情况。
  - 使用uvmdealloc()释放内存
- 如果某个进程在高于sbrk()分配的任何虚拟内存地址上出现页错误，则终止该进程。
  - fault_va < p->sz
- 在fork()中正确处理父到子内存拷贝。
- 处理这种情形：进程从sbrk()向系统调用（如read或write）传递有效地址，但尚未分配该地址的内存。
  - 修改syscall.c中的argaddr()函数
- 正确处理内存不足：如果在页面错误处理程序中执行kalloc()失败，则终止当前进程。
- 处理用户栈下面的无效页面上发生的错误。  
  - fault_va > PGROUNDDOWN(p->trapframe->sp)
  - PGROUNDUP(p->trapframe->sp) - 1 > fault_va

# 缺页
- 陷入内核
  - r_scause() == 13/15
  - 分配内存
- 回到用户空间