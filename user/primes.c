#include "kernel/types.h"
#include "user.h"

// 思路：使用管道将数字一遍一遍传递
// 每个进程开启一个管道过滤，并fork
// 难点：管道结合fork 以及管道进程回收

#define PIPE_READ 0
#define PIPE_WRITE 1

/**
 * @brief 上一个管道是否有数据
 * @param pipe 管道
 * @param num_first_dst 用于存储第一个数据的地址
 * @return 如果没有数据返回 0
 */

int pipe_has_data(int pipe[2], int *num_first_dst)
{
    if(read(pipe[PIPE_READ], num_first_dst, sizeof(int)) == sizeof(int)){
        printf("prime %d\n", *num_first_dst);
        return 1;
    }
    return 0;
}

/**
 * @brief 读取前一个管道的数据，将不能被first整除的写入下一个管道
 * @param p_prev 上一个管道
 * @param p_next 下一个管道
 * @param first 第一个数据，用作整除判断
 */
void fliter(int p_prev[2], int p_next[2], int num_first)
{
    int data;
    while(read(p_prev[PIPE_READ], &data, sizeof(int)) > 0){
        if(data % num_first != 0){
            write(p_next[PIPE_WRITE], &data, sizeof(int));
        }
    }
    close(p_prev[PIPE_READ]);
    close(p_next[PIPE_WRITE]);
}

// 主函数
/**
 * @brief 寻找素数
 * @param p_prev 上一个管道
 */

void primes(int p_prev[2]) 
{
    // 关闭写端
  close(p_prev[PIPE_WRITE]);
 
  int num_first;
  if (pipe_has_data(p_prev, &num_first)) {
      int p_next[2];
      if (pipe(p_next) < 0) {
          printf("pipe error\n");
          exit(-1);
      }
      // 在当前管道进行过滤
      fliter(p_prev, p_next, num_first);

      // fork 创建下一个管道
      if (fork() == 0) {
          primes(p_next);
      } else {
        close(p_next[PIPE_READ]);
        wait(0);
      }
  }
  exit(0);
}

int main(int argc, char *argv[]) 
{
  int p_fa[2];
  if(pipe(p_fa) < 0){
    printf("pipe error\n");
    exit(-1); //返回错误码 -1
  }
   
  // 写入初始的数据
  for (int i = 2; i <= 35; i++) {
    write(p_fa[1], &i, sizeof(i));
  }
  
  // 子进程执行，父进程等待
  if (fork() == 0) {
    primes(p_fa);
  } else {
    close(p_fa[PIPE_WRITE]);
    close(p_fa[PIPE_READ]);
    wait(0);
  }

  exit(0);
}