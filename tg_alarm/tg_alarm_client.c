/* 上位机侧：只负责把"报警"标志发给下位机 tg_forwarder，不碰串口和 CAN。 */
#include "tg_alarm.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define TG_DEFAULT_HOST "127.0.0.1"
#define TG_DEFAULT_PORT "9527"
#define TG_MSG_START    "ALARM_START"
#define TG_RETRIES      3
#define TG_TIMEOUT_MS   300

int tg_alarm_start(void)
{
    const char *host = getenv("TG_ALARM_HOST");
    const char *port = getenv("TG_ALARM_PORT");
    if (!host || !*host) host = TG_DEFAULT_HOST;
    if (!port || !*port) port = TG_DEFAULT_PORT;

    struct addrinfo hints, *res = NULL;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    int gai = getaddrinfo(host, port, &hints, &res);
    if (gai != 0 || !res) {
        fprintf(stderr, "[tg_alarm] bad address %s:%s: %s\n", host, port, gai_strerror(gai));
        return -1;
    }

    int fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        fprintf(stderr, "[tg_alarm] socket: %s\n", strerror(errno));
        freeaddrinfo(res);
        return -1;
    }
    /* connect 之后，下位机没在运行时能很快收到 ECONNREFUSED */
    if (connect(fd, res->ai_addr, res->ai_addrlen) < 0) {
        fprintf(stderr, "[tg_alarm] connect %s:%s: %s\n", host, port, strerror(errno));
        freeaddrinfo(res);
        close(fd);
        return -1;
    }
    freeaddrinfo(res);

    /* UDP 可能丢包：发送后等应答，最多重试 3 次（重复报警是幂等的） */
    for (int i = 0; i < TG_RETRIES; i++) {
        if (send(fd, TG_MSG_START, strlen(TG_MSG_START), 0) < 0 && errno != ECONNREFUSED)
            continue;

        struct pollfd p = { fd, POLLIN, 0 };
        if (poll(&p, 1, TG_TIMEOUT_MS) <= 0)
            continue;

        char buf[256];
        ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);
        if (n < 0) {
            if (errno == ECONNREFUSED) {
                fprintf(stderr, "[tg_alarm] %s:%s refused: tg_forwarder not running?\n", host, port);
                close(fd);
                return -1;
            }
            continue;
        }
        buf[n] = '\0';
        close(fd);
        if (strncmp(buf, "OK", 2) == 0)
            return 0;
        fprintf(stderr, "[tg_alarm] forwarder: %s\n", buf);
        return -1;
    }

    close(fd);
    fprintf(stderr, "[tg_alarm] no reply from %s:%s (tg_forwarder not running?)\n", host, port);
    return -1;
}
