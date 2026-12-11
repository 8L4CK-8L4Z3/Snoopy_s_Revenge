/*
 * net.h - lightweight non-blocking TCP networking for 2-to-4-player LAN races.
 * Host acts as a star relay (up to NET_MAX_PLAYERS = 4 total players), sends
 * the LevelData (as SNP1- code), and broadcasts compact board snapshots so
 * every player sees all boards live (side-by-side for 2P, 2x2 grid for 3-4P).
 */
#ifndef NET_H
#define NET_H

#include <stddef.h>
#include <stdint.h>
#include "game.h"
#include "level.h"

#define NET_PORT        7777
#define NET_MAX_PLAYERS 4
#define NET_MAX_PEERS   (NET_MAX_PLAYERS - 1)

/* Compact snapshot sent over TCP for live multi-board rendering. */
typedef struct {
    unsigned char magic[4];     /* "SNPN" */
    unsigned char player_id;    /* 0 = host (P1), 1..3 = clients (P2..P4) */
    unsigned char total_players;/* 2..NET_MAX_PLAYERS */
    unsigned char pad[2];       /* alignment padding */
    unsigned char sx, sy, face, birds;
    unsigned char lives, state, nballs, npatrol;
    unsigned char blink_phase, mbird_on, mbird_x, mbird_y;
    int32_t time_left_ms;
    int32_t laser_ms;
    unsigned char cell[LV_H][LV_W];
    unsigned char floor[LV_H][LV_W];
    unsigned char ball_xy[MAX_BALLS][3];    /* x, y, solid */
    unsigned char pat_xy[MAX_PATROLS][3];   /* x, y, dir */
} NetSnap;

typedef struct {
    unsigned char buf[sizeof(NetSnap) * 2];
    size_t len;
} NetRx;

typedef struct {
    int sock;                       /* client->host socket (or peers[0] on host) */
    int listen;                     /* listening socket (host only), or -1 */
    int is_host;                    /* 1 = host (P1), 0 = client (P2..P4) */
    int my_id;                      /* local player slot: 0..NET_MAX_PLAYERS-1 */
    int nplayers;                   /* total players in race (2..NET_MAX_PLAYERS) */
    int peers[NET_MAX_PEERS];       /* host's client sockets (-1 = empty/gone) */
    int npeers;                     /* number of joined clients (0..NET_MAX_PEERS) */
    NetRx rx;                       /* client RX buffer */
    NetRx peer_rx[NET_MAX_PEERS];   /* host per-client RX buffers */
} NetConn;

/* Close all peer and listening sockets and reset connection state.
 * IN/OUT nc : connection handle to close. */
void net_close(NetConn *nc);

/* Host: start listening on port (0 = NET_PORT) for up to NET_MAX_PEERS clients.
 * RETURN 1 on success. */
int net_host_start(NetConn *nc, int port);

/* Host: non-blocking check for a newly joining client (up to NET_MAX_PLAYERS total).
 * Keeps listening until net_host_broadcast_level() is called or room is full.
 * RETURN 1 if a new player joined, 0 if none yet, -1 on error. */
int net_host_poll(NetConn *nc);

/* Get best-guess local LAN IP string into out (falls back to 127.0.0.1). */
void net_local_ip(char *out, int size);

/* Client: connect to host_ip:port (non-blocking with 3s timeout). RETURN 1 on success. */
int net_join(NetConn *nc, const char *host_ip, int port);

/* Host (2P compatibility): send LevelData to peers[0]. RETURN 1 on success. */
int net_send_level(NetConn *nc, const LevelData *ld);

/* Host (2..4P): close listen socket and send level + slot assignment to all joined peers.
 * RETURN number of peers successfully synced (0 on total failure). */
int net_host_broadcast_level(NetConn *nc, const LevelData *ld);

/* Client: receive and validate the level (and player slot/count) during handshake.
 * IN nc : connected peer   OUT ld : decoded level   OUT why : error buffer
 * IN why_size : size of why   RETURN 1 on success. */
int net_recv_level(NetConn *nc, LevelData *ld, char *why, int why_size);

/* Pack a live Game state into a compact NetSnap for transmission.
 * IN g : source game   OUT snap : packed snapshot. */
void net_pack_game(const Game *g, NetSnap *snap);

/* Unpack a received NetSnap into a Game struct for multi-board rendering.
 * IN snap : received snapshot   IN ld : level metadata   IN/OUT g : target game. */
void net_unpack_game(const NetSnap *snap, const LevelData *ld, Game *g);

/* Non-blocking send of a NetSnap to peer (or all peers on host).
 * RETURN 1 if sent, 0 if socket would block, -1 on disconnect/error. */
int net_send_snap(NetConn *nc, const NetSnap *snap);

/* Reliable (briefly blocking) send of a NetSnap for ready/end-of-race sync.
 * Tags player_id/total_players and broadcasts to all connected peers.
 * RETURN 1 if at least one peer received it, 0 on disconnect/error. */
int net_send_snap_reliable(NetConn *nc, const NetSnap *snap);

/* Non-blocking receive of the latest NetSnap (2P compatibility).
 * RETURN 1 if a new snap arrived, 0 if none yet, -1 on disconnect. */
int net_recv_snap(NetConn *nc, NetSnap *snap);

/* Poll all connected sockets for incoming NetSnaps; on host, relays each
 * client's snapshot to all other connected clients automatically.
 * OUT snaps : receives up to max_snaps snapshots
 * RETURN number of snaps received (>= 0), or -1 if all peers disconnected. */
int net_poll_snaps(NetConn *nc, NetSnap *snaps, int max_snaps);

#endif
