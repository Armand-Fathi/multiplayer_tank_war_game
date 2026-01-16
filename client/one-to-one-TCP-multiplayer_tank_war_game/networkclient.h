#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 连接服务器（一对一 TCP）
int net_connect(const char *ip, int port);

// 发送指令字符串
int net_send(const char *msg);

// 非阻塞接收
// 返回 >0: 接收到的字节数
// 返回 0: 当前无数据
// 返回 -1: 错误或断开
int net_recv(char *buffer, int maxlen);

// 关闭连接
void net_close(void);

#ifdef __cplusplus
}
#endif
