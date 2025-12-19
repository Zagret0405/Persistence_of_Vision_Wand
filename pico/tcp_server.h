#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#define TCP_H_MAX 72
#define TCP_W_MAX 168

extern uint8_t tcp_image_r[TCP_H_MAX][TCP_W_MAX];
extern uint8_t tcp_image_g[TCP_H_MAX][TCP_W_MAX];
extern uint8_t tcp_image_b[TCP_H_MAX][TCP_W_MAX];

extern volatile uint16_t tcp_img_width;

void init_wifi_and_tcp_server(void);

#endif