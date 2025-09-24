# assembly
比较简单
# 栈回溯
- 添加backtrace的原型
- 读取栈指针
  - *(uint64 *)(fp - 8)：先进行地址的增减，再解引用
- 栈页面的顶部和底部地址
  - 栈帧在一个页面内
# 警报
- 添加一个新的sigalarm(interval, handler)系统调用
  - 记得 user:def usys.pl + kernel:syscall.h syscall.c
- 找到名为user/alarmtest.c的文件
  - 编译到内核中
- sys_sigalarm()应该将报警间隔和指向处理程序函数的指针存储在struct proc的新字段中
  - alarm_interval, alarm_handler
- struct proc新增一个新字段。用于跟踪自上一次调用（或直到下一次调用）到进程的报警处理程序间经历了多少滴答；您可以在proc.c的allocproc()中初始化proc字段。
  - alarm_ticks, 记得allocproc()中初始化,freeproc()中清零
- 每一个滴答声，硬件时钟就会强制一个中断，这个中断在kernel/trap.c中的usertrap()中处理
  - 在usertrap()中递增alarm_ticks
  - 当alarm_ticks等于alarm_interval时，重置alarm_ticks为0，并且
    - 保存当前的trapframe到proc的一个新字段中
    - 设置proc的in_alarm_handler字段为1
    - 将proc的trapframe的epc字段设置为proc的alarm_handler字段
- 产生了计时器中断，您只想操纵进程的报警滴答
  - 见提示
- 仅当进程有未完成的计时器时才调用报警函数
  - 防止重复
- 修改usertrap()，以便当进程的报警间隔期满时，用户进程执行处理程序函数。
- 用户报警处理程序需要在完成后调用sigreturn系统调用
  - 多增加一个trapframe保存现场
- 保存和恢复寄存器
  - 使用mmove在两个trapframe中复制寄存器
- 防止对处理程序的重复调用
## 系统调用过程
- ecall save pc to sepc
- usertrap() save user registers to proc struct p->trapframe->epc
- p->trapframe->epc += 4
- execute the syscall
- usertrapret() restore user registers from proc struct p->trapframe->epc
- sret to user space
## alarm执行流程
- 进入内核，保存用户寄存器
- usertrap()
- usertrapret()
- 进入到处理程序的地址
- 完成处理程序
- sigreturn()
- 回到原来执行的位置