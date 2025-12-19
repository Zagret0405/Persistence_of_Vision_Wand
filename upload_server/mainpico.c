#include "lwip/netif.h"
#include "lwip/ip4_addr.h"
#include "lwip/tcp.h"
#include "lwip/pbuf.h"

#define SERVER_PORT 9000
#define H_MAX 72
#define W_MAX 300   

static uint16_t IMG_HEIGHT = 0;
static uint16_t IMG_WIDTH  = 0;

static uint8_t image_r[H_MAX][W_MAX];
static uint8_t image_g[H_MAX][W_MAX];
static uint8_t image_b[H_MAX][W_MAX];

#define RX_MAX_BYTES (4 + H_MAX * W_MAX * 3) 
static uint8_t  rx_buf[RX_MAX_BYTES];
static uint32_t rx_len = 0;
static void parse_rgb_planes(const uint8_t *data, uint32_t len)
{
    if (len < 4) {
        printf("rgb_planes too small\n");
        return;
    }

    uint16_t h = (uint16_t)( data[0] | (data[1] << 8) );
    uint16_t w = (uint16_t)( data[2] | (data[3] << 8) );

    if (h > H_MAX || w > W_MAX) {
        printf("Image too big: %u x %u (max %u x %u)\n",
               h, w, H_MAX, W_MAX);
        return;
    }

    uint32_t plane_size = (uint32_t)h * (uint32_t)w;
    uint32_t need = 4 + plane_size * 3;
    if (len < need) {
        printf("Data incomplete: need %u bytes, have %u\n", need, len);
        return;
    }

    const uint8_t *p = data + 4;


    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            image_r[y][x] = *p++;
        }
    }


    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            image_g[y][x] = *p++;
        }
    }


    for (uint16_t y = 0; y < h; y++) {
        for (uint16_t x = 0; x < w; x++) {
            image_b[y][x] = *p++;
        }
    }

    IMG_HEIGHT = h;
    IMG_WIDTH  = w;

    printf("Got RGB planes: %u x %u\n", IMG_HEIGHT, IMG_WIDTH);
}
static err_t tcp_recv_cb(void *arg, struct tcp_pcb *tpcb,
                         struct pbuf *p, err_t err)
{
    if (!p) {
 
        printf("Connection closed, total %u bytes\n", rx_len);
        parse_rgb_planes(rx_buf, rx_len);
        tcp_close(tpcb);
        return ERR_OK;
    }

    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }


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
int main() {
    stdio_init_all();

    if (cyw43_arch_init()) {
        printf("WiFi init failed!\n");
        return -1;
    }

    cyw43_arch_enable_sta_mode();
    printf("Connecting to WiFi...\n");

    if (cyw43_arch_wifi_connect_blocking(
            WIFI_SSID, WIFI_PASS,
            CYW43_AUTH_WPA2_AES_PSK)) {
        printf("Connect failed\n");
        return -1;
    }

    printf("Connected!\n");
    printf("PicoW IP: %s\n",
           ip4addr_ntoa(netif_ip4_addr(netif_default)));


    start_tcp_server();

    while (1) {
        sleep_ms(1000);
    }
}


