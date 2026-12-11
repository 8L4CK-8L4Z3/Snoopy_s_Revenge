/* net.c - see net.h */
#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "net.h"
#include "share.h"

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef int socklen_t;
  static int wsa_ready = 0;
  static void ensure_wsa(void)
  {
      if (!wsa_ready) {
          WSADATA wsa;
          if (WSAStartup(MAKEWORD(2, 2), &wsa) == 0) wsa_ready = 1;
      }
  }
  static void set_nonblock(int s)
  {
      u_long m = 1;
      ioctlsocket((SOCKET)s, FIONBIO, &m);
  }
  static void close_sock(int s) { if (s >= 0) closesocket((SOCKET)s); }
  static int would_block(void) { return WSAGetLastError() == WSAEWOULDBLOCK; }
  static int connect_in_progress(void) { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
  #include <arpa/inet.h>
  #include <errno.h>
  #include <fcntl.h>
  #include <netinet/in.h>
  #include <netinet/tcp.h>
  #include <signal.h>
  #include <sys/select.h>
  #include <sys/socket.h>
  #include <unistd.h>
  static void ensure_wsa(void) { signal(SIGPIPE, SIG_IGN); }
  static void set_nonblock(int s)
  {
      int fl = fcntl(s, F_GETFL, 0);
      if (fl >= 0) fcntl(s, F_SETFL, fl | O_NONBLOCK);
  }
  static void close_sock(int s) { if (s >= 0) close(s); }
  static int would_block(void) { return errno == EAGAIN || errno == EWOULDBLOCK; }
  static int connect_in_progress(void) { return errno == EINPROGRESS; }
#endif

/* Initialize WSA/SIGPIPE and reset all sockets, slots, and RX buffers in nc. */
static void net_init(NetConn *nc)
{
    int i;

    ensure_wsa();
    memset(nc, 0, sizeof *nc);
    nc->sock = -1;
    nc->listen = -1;
    nc->nplayers = 1;
    for (i = 0; i < NET_MAX_PEERS; i++) nc->peers[i] = -1;
}

void net_close(NetConn *nc)
{
    int i;

    if (!nc->is_host) close_sock(nc->sock);
    for (i = 0; i < NET_MAX_PEERS; i++) {
        close_sock(nc->peers[i]);
        nc->peers[i] = -1;
        nc->peer_rx[i].len = 0;
    }
    close_sock(nc->listen);
    nc->sock = -1;
    nc->listen = -1;
    nc->npeers = 0;
    nc->rx.len = 0;
}

int net_host_start(NetConn *nc, int port)
{
    struct sockaddr_in addr;
    int s, opt = 1;

    net_init(nc);
    if (port <= 0) port = NET_PORT;
    s = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, (const char *)&opt, sizeof opt);
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((unsigned short)port);
    if (bind(s, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        listen(s, NET_MAX_PEERS) < 0) {
        close_sock(s);
        return 0;
    }
    set_nonblock(s);
    nc->listen = s;
    nc->is_host = 1;
    nc->my_id = 0;
    nc->nplayers = 1;
    return 1;
}

int net_host_poll(NetConn *nc)
{
    struct sockaddr_in peer;
    socklen_t len = sizeof peer;
    int c;

    if (nc->listen < 0 || nc->npeers >= NET_MAX_PEERS) return 0;
    c = (int)accept(nc->listen, (struct sockaddr *)&peer, &len);
    if (c < 0) return would_block() ? 0 : -1;
    set_nonblock(c);
    {
        int one = 1;
        setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    }
    nc->peers[nc->npeers] = c;
    nc->peer_rx[nc->npeers].len = 0;
    if (nc->npeers == 0) nc->sock = c;
    nc->npeers++;
    nc->nplayers = 1 + nc->npeers;
    if (nc->npeers >= NET_MAX_PEERS) {
        close_sock(nc->listen);
        nc->listen = -1;
    }
    return 1;
}

void net_local_ip(char *out, int size)
{
    struct sockaddr_in dst, name;
    socklen_t len = sizeof name;
    int s;

    ensure_wsa();
    snprintf(out, (size_t)size, "127.0.0.1");
    s = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (s < 0) return;
    memset(&dst, 0, sizeof dst);
    dst.sin_family = AF_INET;
    dst.sin_port = htons(53);
    inet_pton(AF_INET, "8.8.8.8", &dst.sin_addr);
    if (connect(s, (struct sockaddr *)&dst, sizeof dst) == 0 &&
        getsockname(s, (struct sockaddr *)&name, &len) == 0) {
        const char *p = inet_ntoa(name.sin_addr);
        if (p && p[0]) snprintf(out, (size_t)size, "%s", p);
    }
    close_sock(s);
}

int net_join(NetConn *nc, const char *host_ip, int port)
{
    struct sockaddr_in addr;
    int s;

    net_init(nc);
    if (port <= 0) port = NET_PORT;
    s = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;
    memset(&addr, 0, sizeof addr);
    addr.sin_family = AF_INET;
    addr.sin_port = htons((unsigned short)port);
    if (inet_pton(AF_INET, host_ip, &addr.sin_addr) != 1) {
        close_sock(s);
        return 0;
    }
    set_nonblock(s);
    if (connect(s, (struct sockaddr *)&addr, sizeof addr) < 0) {
        if (!connect_in_progress()) {
            close_sock(s);
            return 0;
        }
        {
            fd_set wfds;
            struct timeval tv = { 3, 0 };
            int err = 0;
            socklen_t elen = sizeof err;
            FD_ZERO(&wfds);
            FD_SET(s, &wfds);
            if (select(s + 1, NULL, &wfds, NULL, &tv) <= 0 ||
                getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&err, &elen) < 0 ||
                err != 0) {
                close_sock(s);
                return 0;
            }
        }
    }
    {
        int one = 1;
        setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof one);
    }
    nc->sock = s;
    nc->is_host = 0;
    nc->my_id = 1;
    nc->nplayers = 2;
    return 1;
}

/* Reliably send all n bytes of buf over non-blocking socket sock (with select).
 * RETURN 1 if all bytes were sent, 0 on error or timeout. */
static int send_all(int sock, const char *buf, size_t n)
{
    size_t sent = 0;
    int tries = 0;
    while (sent < n && tries++ < 200) {
        int r = (int)send(sock, buf + sent, (int)(n - sent), 0);
        if (r > 0) { sent += (size_t)r; continue; }
        if (r < 0 && would_block()) {
            fd_set wfds;
            struct timeval tv = { 0, 10000 };
            FD_ZERO(&wfds);
            FD_SET(sock, &wfds);
            select(sock + 1, NULL, &wfds, NULL, &tv);
            continue;
        }
        return 0;
    }
    return sent == n;
}

/* Receive one newline-terminated line into buf (up to max - 1 chars) from sock.
 * RETURN 1 on success, 0 on disconnect, overflow, or timeout. */
static int recv_line(int sock, char *buf, size_t max)
{
    size_t pos = 0;
    int tries = 0;
    while (pos + 1 < max && tries++ < 3000) {
        char ch;
        int r = (int)recv(sock, &ch, 1, 0);
        if (r == 1) {
            if (ch == '\n') { buf[pos] = 0; return 1; }
            if (ch != '\r') buf[pos++] = ch;
            continue;
        }
        if (r < 0 && would_block()) {
            fd_set rfds;
            struct timeval tv = { 0, 10000 };
            FD_ZERO(&rfds);
            FD_SET(sock, &rfds);
            select(sock + 1, &rfds, NULL, NULL, &tv);
            continue;
        }
        return 0;
    }
    return 0;
}

int net_send_level(NetConn *nc, const LevelData *ld)
{
    char code[SHARE_CODE_MAX + 4];
    size_t len;

    if (nc->sock < 0 || !share_encode(ld, code, SHARE_CODE_MAX)) return 0;
    len = strlen(code);
    code[len++] = '\n';
    code[len] = 0;
    return send_all(nc->sock, code, len);
}

int net_host_broadcast_level(NetConn *nc, const LevelData *ld)
{
    char code[SHARE_CODE_MAX], line[SHARE_CODE_MAX + 32];
    int i, ok = 0;

    if (!nc->is_host || nc->npeers <= 0 || !share_encode(ld, code, sizeof code))
        return 0;
    close_sock(nc->listen);
    nc->listen = -1;
    nc->nplayers = 1 + nc->npeers;
    for (i = 0; i < nc->npeers; i++) {
        if (nc->peers[i] < 0) continue;
        snprintf(line, sizeof line, "NP %d %d %s\n", nc->nplayers, i + 1, code);
        if (send_all(nc->peers[i], line, strlen(line))) {
            ok++;
        } else {
            close_sock(nc->peers[i]);
            nc->peers[i] = -1;
        }
    }
    return ok;
}

int net_recv_level(NetConn *nc, LevelData *ld, char *why, int why_size)
{
    char line[SHARE_CODE_MAX + 32];
    const char *code = line;

    if (nc->sock < 0) return 0;
    if (!recv_line(nc->sock, line, sizeof line)) {
        snprintf(why, (size_t)why_size, "connection lost while receiving level");
        return 0;
    }
    if (strncmp(line, "NP ", 3) == 0) {
        int np = 2, slot = 1, off = 0;
        if (sscanf(line, "NP %d %d %n", &np, &slot, &off) >= 2 && off > 0 &&
            np >= 2 && np <= NET_MAX_PLAYERS && slot >= 1 && slot < np) {
            nc->nplayers = np;
            nc->my_id = slot;
            code = line + off;
        }
    } else {
        nc->nplayers = 2;
        nc->my_id = 1;
    }
    return share_decode(code, ld, why, (size_t)why_size);
}

void net_pack_game(const Game *g, NetSnap *snap)
{
    int i;

    memset(snap, 0, sizeof *snap);
    memcpy(snap->magic, "SNPN", 4);
    snap->sx = (unsigned char)g->sx;
    snap->sy = (unsigned char)g->sy;
    snap->face = (unsigned char)g->face;
    snap->birds = (unsigned char)g->birds;
    snap->lives = (unsigned char)g->lives;
    snap->state = (unsigned char)g->state;
    snap->nballs = (unsigned char)g->nballs;
    snap->npatrol = (unsigned char)g->npatrol;
    snap->blink_phase = (unsigned char)g->blink_phase;
    snap->mbird_on = (unsigned char)g->mbird.on;
    snap->mbird_x = (unsigned char)g->mbird.x;
    snap->mbird_y = (unsigned char)g->mbird.y;
    snap->time_left_ms = (int32_t)htonl((uint32_t)(int32_t)g->time_left_ms);
    snap->laser_ms = (int32_t)htonl((uint32_t)(int32_t)g->laser_ms);
    memcpy(snap->cell, g->cell, sizeof snap->cell);
    memcpy(snap->floor, g->floor, sizeof snap->floor);
    for (i = 0; i < g->nballs && i < MAX_BALLS; i++) {
        snap->ball_xy[i][0] = (unsigned char)g->ball[i].x;
        snap->ball_xy[i][1] = (unsigned char)g->ball[i].y;
        snap->ball_xy[i][2] = (unsigned char)g->ball[i].solid;
    }
    for (i = 0; i < g->npatrol && i < MAX_PATROLS; i++) {
        snap->pat_xy[i][0] = (unsigned char)g->patrol[i].x;
        snap->pat_xy[i][1] = (unsigned char)g->patrol[i].y;
        snap->pat_xy[i][2] = (unsigned char)g->patrol[i].dir;
    }
}

void net_unpack_game(const NetSnap *snap, const LevelData *ld, Game *g)
{
    int i;

    if (g->level == 0) game_start_level(g, 1, ld, snap->lives, 0);
    g->sx = snap->sx < LV_W ? snap->sx : 0;
    g->sy = snap->sy < LV_H ? snap->sy : 0;
    g->face = snap->face & 3;
    g->birds = snap->birds;
    g->lives = snap->lives;
    g->state = snap->state;
    g->nballs = snap->nballs <= MAX_BALLS ? snap->nballs : MAX_BALLS;
    g->npatrol = snap->npatrol <= MAX_PATROLS ? snap->npatrol : MAX_PATROLS;
    g->blink_phase = snap->blink_phase != 0;
    g->mbird.on = snap->mbird_on != 0;
    g->mbird.x = snap->mbird_x < LV_W ? snap->mbird_x : 0;
    g->mbird.y = snap->mbird_y < LV_H ? snap->mbird_y : 0;
    g->time_left_ms = (int32_t)ntohl((uint32_t)snap->time_left_ms);
    g->laser_ms = (int32_t)ntohl((uint32_t)snap->laser_ms);
    memcpy(g->cell, snap->cell, sizeof g->cell);
    memcpy(g->floor, snap->floor, sizeof g->floor);
    for (i = 0; i < g->nballs; i++) {
        g->ball[i].x = snap->ball_xy[i][0] < LV_W ? snap->ball_xy[i][0] : 0;
        g->ball[i].y = snap->ball_xy[i][1] < LV_H ? snap->ball_xy[i][1] : 0;
        g->ball[i].solid = snap->ball_xy[i][2] != 0;
    }
    for (i = 0; i < g->npatrol; i++) {
        g->patrol[i].x = snap->pat_xy[i][0] < LV_W ? snap->pat_xy[i][0] : 0;
        g->patrol[i].y = snap->pat_xy[i][1] < LV_H ? snap->pat_xy[i][1] : 0;
        g->patrol[i].dir = snap->pat_xy[i][2] & 3;
    }
    game_reveal(g);
}

/* Send one NetSnap over socket s (non-blocking, finishing any partial write).
 * RETURN 1 if sent, 0 if would block, -1 on error/disconnect. */
static int send_snap_sock(int s, const NetSnap *snap)
{
    const char *p = (const char *)snap;
    int r;

    if (s < 0) return -1;
    r = (int)send(s, p, (int)sizeof *snap, 0);
    if (r == (int)sizeof *snap) return 1;
    if (r > 0) return send_all(s, p + r, sizeof *snap - (size_t)r) ? 1 : -1;
    if (r < 0 && would_block()) return 0;
    return -1;
}

int net_send_snap(NetConn *nc, const NetSnap *snap)
{
    NetSnap tagged = *snap;
    int i, sent = 0, alive = 0;

    tagged.player_id = (unsigned char)nc->my_id;
    tagged.total_players = (unsigned char)nc->nplayers;
    if (!nc->is_host) return send_snap_sock(nc->sock, &tagged);
    for (i = 0; i < nc->npeers; i++) {
        if (nc->peers[i] < 0) continue;
        alive++;
        if (send_snap_sock(nc->peers[i], &tagged) >= 0) sent++;
    }
    return alive == 0 ? -1 : (sent > 0 ? 1 : 0);
}

int net_send_snap_reliable(NetConn *nc, const NetSnap *snap)
{
    NetSnap tagged = *snap;
    int i, sent = 0;

    tagged.player_id = (unsigned char)nc->my_id;
    tagged.total_players = (unsigned char)nc->nplayers;
    if (!nc->is_host)
        return nc->sock >= 0 && send_all(nc->sock, (const char *)&tagged, sizeof tagged);
    for (i = 0; i < nc->npeers; i++) {
        if (nc->peers[i] < 0) continue;
        if (send_all(nc->peers[i], (const char *)&tagged, sizeof tagged)) sent++;
    }
    return sent > 0;
}

/* Drain incoming NetSnaps from socket s using buffer rx into snaps[0..max-1].
 * RETURN count received (>= 0), or -1 on disconnect. */
static int recv_snaps_sock(int s, NetRx *rx, NetSnap *snaps, int max)
{
    int got = 0;

    if (s < 0) return -1;
    for (;;) {
        int r;
        if (rx->len >= sizeof rx->buf) rx->len = 0;
        r = (int)recv(s, (char *)(rx->buf + rx->len),
                      (int)(sizeof rx->buf - rx->len), 0);
        if (r > 0) {
            rx->len += (size_t)r;
            while (rx->len >= sizeof(NetSnap)) {
                if (memcmp(rx->buf, "SNPN", 4) == 0) {
                    if (got < max) {
                        memcpy(&snaps[got], rx->buf, sizeof(NetSnap));
                        got++;
                    } else if (max > 0) {
                        memcpy(&snaps[max - 1], rx->buf, sizeof(NetSnap));
                    }
                    rx->len -= sizeof(NetSnap);
                    if (rx->len > 0)
                        memmove(rx->buf, rx->buf + sizeof(NetSnap), rx->len);
                } else {
                    rx->len--;
                    memmove(rx->buf, rx->buf + 1, rx->len);
                }
            }
            continue;
        }
        if (r == 0) return got > 0 ? got : -1;
        if (would_block()) break;
        return got > 0 ? got : -1;
    }
    return got;
}

int net_recv_snap(NetConn *nc, NetSnap *snap)
{
    if (!nc->is_host) return recv_snaps_sock(nc->sock, &nc->rx, snap, 1);
    return recv_snaps_sock(nc->peers[0], &nc->peer_rx[0], snap, 1);
}

int net_poll_snaps(NetConn *nc, NetSnap *snaps, int max_snaps)
{
    int i, j, total = 0, alive = 0;

    if (!nc->is_host)
        return recv_snaps_sock(nc->sock, &nc->rx, snaps, max_snaps);

    for (i = 0; i < nc->npeers; i++) {
        NetSnap local[4];
        int r, k;
        if (nc->peers[i] < 0) continue;
        r = recv_snaps_sock(nc->peers[i], &nc->peer_rx[i], local, 4);
        if (r < 0) {
            close_sock(nc->peers[i]);
            nc->peers[i] = -1;
            continue;
        }
        alive++;
        for (k = 0; k < r; k++) {
            local[k].player_id = (unsigned char)(i + 1);
            local[k].total_players = (unsigned char)nc->nplayers;
            if (total < max_snaps) snaps[total++] = local[k];
            /* Relay this client's snapshot to all other connected clients */
            for (j = 0; j < nc->npeers; j++)
                if (j != i && nc->peers[j] >= 0)
                    send_snap_sock(nc->peers[j], &local[k]);
        }
    }
    return alive == 0 ? -1 : total;
}
