# Uthread
- 创建线程和保存/恢复寄存器以在线程之间切换
  - 用户级线程
  - 无需维护内核栈与用户栈的切换
- thread_create() 
  - 初始化结构体
- thread_schedule()
  - 切换上下文
- thread_switch
  - 保存被切换线程的寄存器，恢复切换到线程的寄存器，并返回到后一个线程指令中最后停止的点。
  - 参考x86的上下文切换
- 修改struct thread
# Using thread
- 为什么两个线程都丢失了键，而不是一个线程？
- put和get中插入lock和unlock语句
- 调用pthread_mutex_init初始化互斥锁
# Barrier
- pthread_cond_wait在调用时释放mutex，并在返回前重新获取mutex。
- bstate.round记录当前轮数
- 