# 适配掩码
1. 追踪进程，所以修改proc:在 `proc` 结构体中添加 `trace_mask` 字段，用于记录需要追踪的系统调用。
2. fork 需要继承
3. 修改系统调用代码:根据 `trace_mask` 判断是否需要打印系统调用追踪信息。
4. 系统调用增加相关定义
# 收集信息
1. sysinfo需要将一个struct sysinfo复制回用户空间；
2. 要获取空闲内存量，请在kernel/kalloc.c中添加一个函数
3. 要获取进程数，请在kernel/proc.c中添加一个函数
4. 在def里面添加说明
5. 在user.h中添加sysinfo的声明，需要前向定义结构体