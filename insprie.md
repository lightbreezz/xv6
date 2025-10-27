# 打印页表
- 可以将vmprint()放在kernel/vm.c中
- 使用定义在kernel/riscv.h末尾处的宏
  - 就是掌握页表之间的转换
- 函数freewalk可能会对你有所启发
  - 遍历页表的递归函数
- 在kernel/proc.c的scheduler()中调用vmprint()，打印当前进程的页表
# 每个进程一个内核页表
- 恒等映射：允许内核直接解引用用户指针。
  - 去掉PTE_U位
- 在struct proc中为进程的内核页表增加一个字段
  - k_pagetable
- 实现一个修改版的kvminit，在allocproc中调用这个函数
  - 这个函数创建一个新的内核页表，并且在其中包含内核地址空间的恒等映射
  - 注意：不能映射PLIC寄存器，通过后面panic打印出来的结果可以印证这一点
- 确保每一个进程的内核页表都关于该进程的内核栈有一个映射。在未修改的XV6中，所有的内核栈都在procinit中设置。你将要把这个功能部分或全部的迁移到allocproc中
  - 记得freeproc也要释放相应内核栈  
- 修改scheduler()来加载进程的内核页表到核心的satp寄存器(参阅kvminithart来获取启发)。不要忘记在调用完w_satp()后调用sfence_vma()
  - 直接仿写即可
- 没有进程运行时scheduler()应当使用kernel_pagetable
  - 重新修改映射映射回来
- 在freeproc中释放一个进程的内核页表
  - kstack
- 你需要一种方法来释放页表，而不必释放叶子物理内存页面。
  - 调用uvmunmap，其中do_free参数设为0
  - 注意这点需要做，不然内存不够
- 调试页表时，也许vmprint能派上用场
- 修改XV6本来的函数或新增函数都是允许的；你或许至少需要在kernel/vm.c和kernel/proc.c中这样做（但不要修改kernel/vmcopyin.c, kernel/stats.c, user/usertests.c, 和user/stats.c）
- 页表映射丢失很可能导致内核遭遇页面错误。这将导致打印一段包含sepc=0x00000000XXXXXXXX的错误提示。你可以在kernel/kernel.asm通过查询XXXXXXXX来定位错误。
  - 非常有用s
# 将用户空间的映射添加到每个进程的内核页表
- 先用对copyin_new的调用替换copyin()，确保正常工作后再去修改copyinstr
- 在内核更改进程的用户映射的每一处，都以相同的方式更改进程的内核页表。包括fork(), exec(), 和sbrk().
  - sbrk调用growproc实现增长
  - 调用uvmunmap，其中do_free参数设为0，否则大量分配释放会导致内存不够
- 不要忘记在userinit的内核页表中包含第一个进程的用户页表
  - 记得，不然会导致trapline not mapped
- 用户地址的PTE在进程的内核页表中需要什么权限？(在内核模式下，无法访问设置了PTE_U的页面)
- 别忘了上面提到的PLIC限制
  - growproc 先检查下

# 其他
这里面涉及大量测试函数，注意最好增加返回值检查，完成相应逻辑