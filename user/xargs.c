#include "kernel/types.h"
#include "user/user.h"

#include "kernel/param.h"

#define MAX_SZIE 128

// 难点：状态机
// 特别是 左侧有参数的换行 左侧为空格的换行

enum state {
  ST_WAIT,         // 等待参数输入(初始状态/空字符)
  ST_ARG,          // 处理参数中
  ST_ARG_END,      // 参数结束
  ST_ARG_LINE_END, // 左侧有参数的换行，例如"arg\n"
  ST_SPACE_LINE_END,     // 左侧为空格的换行，例如"arg  \n""
  ST_END           // 结束，EOF
};

// 字符类型定义
enum char_type {
    C_CHAR,
    C_SPACE,
  C_LINE_END
};

enum char_type  get_char_type(char cc){
    switch (cc)
    {
    case ' ':
       return C_SPACE;
    case '\n':
       return C_LINE_END;
    default:
        return C_CHAR;
    }
}

/**
 * @brief 状态转换
 * @param cur 当前的状态
 * @param cc 读取的字符
 * @return enum state 下一个状态
 */
enum state transform_to_next_state(enum state cur, enum char_type cc)
{
  switch (cur) {
  case ST_WAIT:
    if (cc == C_SPACE)    return ST_WAIT;
    if (cc == C_LINE_END) return ST_SPACE_LINE_END;
    if (cc == C_CHAR)     return ST_ARG;
    break;
  case ST_ARG:
    if (cc == C_SPACE)    return ST_ARG_END;
    if (cc == C_LINE_END) return ST_ARG_LINE_END;
    if (cc == C_CHAR)     return ST_ARG;
    break;
  case ST_ARG_END:
    if (cc == C_SPACE)    return ST_WAIT;
    if (cc == C_LINE_END) return ST_SPACE_LINE_END;
    if (cc == C_CHAR)     return ST_ARG;
    break;
    // 一行结束了
  case ST_ARG_LINE_END:
  case ST_SPACE_LINE_END:
    if (cc == C_SPACE)    return ST_WAIT;
    if (cc == C_LINE_END) return ST_SPACE_LINE_END;
    if (cc == C_CHAR)     return ST_ARG;
    break;
  default:
    break;
  }
  return ST_END;
}

void clearArgv(char *x_argv[MAXARG], int start)
{
    for (int i = start; i < MAXARG; i++) {
        x_argv[i] = 0;
    }
}

int main(int argc, char *argv[])
{
    if (argc >= MAXARG){
        fprintf(2, "xargs: too many arguments\n");
        exit(1);
    }

    // 缓冲区，一个一个char读进来
    char lines[MAX_SZIE];
    char *p = lines; // 处理到那里
    // 全部初始化为空
    char *x_argv[MAXARG] = {0};

    // 拷贝复制
    // 忽略第一个，因为第一个是 xargs
    for (int i = 1; i < argc; i++) {
        x_argv[i - 1] = argv[i];
    }
    int arg_start = 0;
    int arg_end = 0;
    int arg_cnt = argc - 1;

    enum state now_state = ST_WAIT;

    while (now_state != ST_END) {
        // 防止缓冲区溢出
        if (p >= lines + MAX_SZIE -1){
            fprintf(2, "xargs: too long arguments\n");
            exit(1);
        }
        if (read(0, p, sizeof(char)) != sizeof(char)) {
            // 读取为空，直接退出
            now_state = ST_END;
        } else {
            now_state = transform_to_next_state(now_state, get_char_type(*p));
        }
        arg_end++;

        switch (now_state)
        {
        case ST_WAIT:
            arg_start++;
            // arg_end++;
            break;
        case ST_ARG:
        // 啥都不用干
            break;
        case ST_ARG_END:
        // 参数读取完成
            x_argv[arg_cnt] = &lines[arg_start];
            arg_cnt++;
            arg_start = arg_end;
            *p = '\0';
        case ST_ARG_LINE_END:
            x_argv[arg_cnt] = &lines[arg_start];
            arg_cnt++;
        case ST_SPACE_LINE_END:
            arg_start = arg_end;
            *p = '\0';
            if (fork() == 0) {
                // argv[0] == xargs
                exec(argv[1], x_argv);
                exit(0);
            }
            arg_cnt = argc - 1;
            // 清除后面加进来的参数
            clearArgv(x_argv, arg_cnt);
            wait(0);
        default:
            break;
        }

        p++;
    }
    exit(0);

}