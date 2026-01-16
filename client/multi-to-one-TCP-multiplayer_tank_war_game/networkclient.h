#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// 连接服务器（多对一 TCP）
// 成功返回 0，失败返回 -1
int net_connect(const char *ip, int port);

// 发送字符串指令（MOVE / FIRE）
int net_send(const char *msg);

// 非阻塞接收
// >0：收到数据
//  0：当前无数据
// -1：连接断开或错误
int net_recv(char *buffer, int maxlen);

// 关闭连接
void net_close(void);

#ifdef __cplusplus
}
#endif
