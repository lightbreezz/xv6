# bigfile测试时间需要更长一些，我使用WSL环境，大概需要240秒
# large file
- bmap
- 第12个应该是一个一级间接块（与当前的一样）；13号应该是你的新二级间接块
- ip->addrs[]、间接块、二级间接块和它所指向的一级间接块以及数据块之间的关系图
  - 有点类似页表
- 使用逻辑块号索引二级间接块及其指向的间接块。
  -  int L2_idx = bn / NADDR1BLOCK;    // 二级间接块
  -  int L1_idx = bn % NADDR1BLOCK;    // 一级间接块
- struct inode和struct dinode在其addrs[]数组中具有相同数量的元素。
- 如果更改NDIRECT的定义，请确保创建一个新的fs.img
- 别忘了把你bread()的每一个块都brelse()。
- 仅根据需要分配间接块和二级间接块，就像原始的bmap()。
- 确保itrunc释放文件的所有块，包括二级间接块。
# 符号链接
- 实现symlink(char *target, char *path)系统调用，该调用在引用由target命名的文件的路径处创建一个新的符号链接。
- 为symlink创建一个新的系统调用号
- 添加文件类型
- 修改open 添加一个新标志（O_NOFOLLOW）
- 如果链接文件也是符号链接，则必须递归地跟随它，直到到达非链接文件为止。
