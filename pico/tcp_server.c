// TCP RGB image server for Pico W, using teacher's project skeleton and libs

#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "pico/stdlib.h"

// lwIP
#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"
#include "lwip/err.h"

#include "connect.h"   // defines WIFI_SSID, WIFI_PASSWORD, country, auth, connectWifi()
#include "tcp_server.h"

// ----------------------------------------------------------------------
// Image buffer configuration
// ----------------------------------------------------------------------

#define SERVER_PORT 9000

uint8_t tcp_image_r[TCP_H_MAX][TCP_W_MAX];
uint8_t tcp_image_g[TCP_H_MAX][TCP_W_MAX];
uint8_t tcp_image_b[TCP_H_MAX][TCP_W_MAX];

#define RX_MAX_BYTES (4 + TCP_H_MAX * TCP_W_MAX * 3)
static uint8_t  rx_buf[RX_MAX_BYTES];
static uint32_t rx_len = 0;

extern volatile int global_width[];

// ----------------------------------------------------------------------
// Parse incoming RGB planes: [2 bytes h][2 bytes w][R plane][G plane][B plane]
// ----------------------------------------------------------------------

static void parse_rgb_planes(const uint8_t *data, uint32_t len)
{
    if (len < 4) {
        printf("rgb_planes too small\n");
        return;
    }

    uint16_t h = (uint16_t)( data[0] | (data[1] << 8) );
    uint16_t w = (uint16_t)( data[2] | (data[3] << 8) );

    if (h > TCP_H_MAX || w > TCP_W_MAX) {return;}

    const uint8_t *p = data + 4;

    // R plane
    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            tcp_image_r[y][x] = *p++;
        }
    }
    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            tcp_image_g[y][x] = *p++;
        }
    }
    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            tcp_image_b[y][x] = *p++;
        }
    }

    global_width[3] = w;
}

// ----------------------------------------------------------------------
// TCP callbacks
// ----------------------------------------------------------------------

static err_t tcp_recv_cb(void *arg, struct tcp_pcb *tpcb,
                         struct pbuf *p, err_t err)
{
    if (!p) {
        // Remote side closed connection
        printf("Connection closed, total %u bytes\n", rx_len);
        parse_rgb_planes(rx_buf, rx_len);
        tcp_close(tpcb);
        return ERR_OK;
    }

    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    // Copy data into rx_buf
    struct pbuf *q = p;
    while (q && rx_len < RX_MAX_BYTES) {
        uint32_t copy_len = q->len;
        if (rx_len + copy_len > RX_MAX_BYTES) {
            copy_len = RX_MAX_BYTES - rx_len;
        }
        memcpy(&rx_buf[rx_len], q->payload, copy_len);
        rx_len += copy_len;
        q = q->next;
    }

    tcp_recved(tpcb, p->tot_len);
    pbuf_free(p);

    return ERR_OK;
}

static err_t tcp_accept_cb(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    if (err != ERR_OK || !newpcb) return ERR_VAL;

    printf("Client connected\n");
    rx_len = 0;
    tcp_recv(newpcb, tcp_recv_cb);
    return ERR_OK;
}

// ----------------------------------------------------------------------
// Start TCP server
// ----------------------------------------------------------------------

static void start_tcp_server(void)
{
    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        printf("tcp_new failed\n");
        return;
    }

    if (tcp_bind(pcb, IP_ANY_TYPE, SERVER_PORT) != ERR_OK) {
        printf("tcp_bind failed\n");
        tcp_close(pcb);
        return;
    }

    pcb = tcp_listen_with_backlog(pcb, 1);
    if (!pcb) {
        printf("tcp_listen failed\n");
        return;
    }

    tcp_accept(pcb, tcp_accept_cb);
    printf("TCP server listening on %d\n", SERVER_PORT);
}

// ----------------------------------------------------------------------
// main(): use teacher's connectWifi() + our TCP server
// ----------------------------------------------------------------------
void init_wifi_and_tcp_server(void)
{
    // 这里调用原来的 connectWifi，你需要确保 connect.h 在这里能找到
    if (connectWifi(country, WIFI_SSID, WIFI_PASSWORD, auth) != 0) {
        printf("WiFi connect failed\n");
        return;
    }
    printf("WiFi connected, starting TCP server...\n");
    start_tcp_server();
}
