#include "nrf52.h"
#include <stdint.h>

/* --- RADIO Register Helpers --- */
#define RADIO_TASKS_TXEN        REG(RADIO_BASE, 0x000)
#define RADIO_TASKS_RXEN        REG(RADIO_BASE, 0x004)
#define RADIO_TASKS_START       REG(RADIO_BASE, 0x008)
#define RADIO_TASKS_STOP        REG(RADIO_BASE, 0x00C)
#define RADIO_TASKS_DISABLE     REG(RADIO_BASE, 0x010)
#define RADIO_EVENTS_READY      REG(RADIO_BASE, 0x100)
#define RADIO_EVENTS_ADDRESS    REG(RADIO_BASE, 0x104)
#define RADIO_EVENTS_PAYLOAD    REG(RADIO_BASE, 0x108)
#define RADIO_EVENTS_END        REG(RADIO_BASE, 0x10C)
#define RADIO_EVENTS_DISABLED   REG(RADIO_BASE, 0x110)
#define RADIO_EVENTS_CRCOK      REG(RADIO_BASE, 0x130)
#define RADIO_SHORTS            REG(RADIO_BASE, 0x200)
#define RADIO_INTENSET          REG(RADIO_BASE, 0x304)
#define RADIO_INTENCLR          REG(RADIO_BASE, 0x308)
#define RADIO_PACKETPTR         REG(RADIO_BASE, 0x504)
#define RADIO_FREQUENCY         REG(RADIO_BASE, 0x508)
#define RADIO_TXPOWER           REG(RADIO_BASE, 0x50C)
#define RADIO_MODE              REG(RADIO_BASE, 0x510)
#define RADIO_PCNF0             REG(RADIO_BASE, 0x514)
#define RADIO_PCNF1             REG(RADIO_BASE, 0x518)
#define RADIO_BASE0             REG(RADIO_BASE, 0x51C)
#define RADIO_BASE1             REG(RADIO_BASE, 0x520)
#define RADIO_PREFIX0           REG(RADIO_BASE, 0x524)
#define RADIO_PREFIX1           REG(RADIO_BASE, 0x528)
#define RADIO_TXADDRESS         REG(RADIO_BASE, 0x52C)
#define RADIO_RXADDRESSES       REG(RADIO_BASE, 0x530)
#define RADIO_CRCCNF            REG(RADIO_BASE, 0x534)
#define RADIO_CRCPOLY           REG(RADIO_BASE, 0x538)
#define RADIO_CRCINIT           REG(RADIO_BASE, 0x53C)
#define RADIO_TIFS              REG(RADIO_BASE, 0x544)
#define RADIO_STATE             REG(RADIO_BASE, 0x550)
#define RADIO_DATAWHITEIV       REG(RADIO_BASE, 0x554)
#define RADIO_DACNF             REG(RADIO_BASE, 0x650)
#define RADIO_POWER             REG(RADIO_BASE, 0xFFC)

/* BLE constants */
#define BLE_ADV_CH37    37
#define BLE_ADV_CH38    38
#define BLE_ADV_CH39    39

#define ADV_IND         0x00
#define SCAN_RSP        0x04
#define CONNECT_IND     0x05

/* BLE access addresses */
#define BLE_ADV_ACCESS_ADDR 0x8E89BED6

/* Short bits */
#define SHORT_READY_START       (1 << 0)
#define SHORT_END_DISABLE       (1 << 1)
#define SHORT_DISABLED_TXEN     (1 << 2)
#define SHORT_DISABLED_RXEN     (1 << 3)

/* BLE state */
enum ble_state {
    BLE_OFF = 0,
    BLE_ADVERTISING,
    BLE_CONNECTED
};

static enum ble_state ble_state;
static uint8_t adv_ch_idx;
static const uint8_t adv_channels[] = { 37, 38, 39 };

/* Our BLE address (random static) */
static const uint8_t ble_addr[6] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0xC0 };

/* Packet buffers */
static uint8_t tx_buf[64] __attribute__((aligned(4)));
static uint8_t rx_buf[64] __attribute__((aligned(4)));

/* Connection state */
static uint32_t conn_access_addr;
static uint32_t conn_crc_init;
static uint16_t conn_interval; /* in 1.25ms units */
static uint16_t conn_latency;
static uint16_t conn_timeout;
static uint8_t conn_hop;
static uint8_t conn_ch_map[5];
static uint8_t conn_ch_idx;
static uint8_t conn_sn;        /* Our sequence number */
static uint8_t conn_nesn;      /* Next expected from peer */
static uint16_t conn_event_count;

/* Remapped data channels */
static uint8_t data_channels[37];
static uint8_t data_ch_count;

/* ATT/GATT processing */
extern void ble_services_handle_att(const uint8_t *data, uint16_t len,
                                     uint8_t *resp, uint16_t *resp_len);
extern void ble_services_init(void);

/* Notification queue */
static uint8_t pending_notify;
static uint8_t notify_handle_hi, notify_handle_lo;
static uint8_t notify_data[20];
static uint8_t notify_len;

/* Pending TX response from previous event (ATT/LL) */
static uint8_t tx_data_ready;

/* Channel frequency mapping */
static uint8_t ble_ch_to_freq(uint8_t ch) {
    if (ch == 37) return 2;
    if (ch == 38) return 26;
    if (ch == 39) return 80;
    if (ch <= 10) return ch * 2 + 4;
    return ch * 2 + 6; /* ch 11-36 */
}

static void remap_channels(void) {
    data_ch_count = 0;
    for (int i = 0; i < 37; i++) {
        if (conn_ch_map[i / 8] & (1 << (i % 8)))
            data_channels[data_ch_count++] = i;
    }
}

static uint8_t next_data_channel(void) {
    /* BLE channel selection algorithm #1 */
    uint8_t unmapped = (conn_ch_idx + conn_hop) % 37;
    conn_ch_idx = unmapped;
    if (conn_ch_map[unmapped / 8] & (1 << (unmapped % 8)))
        return unmapped;
    return data_channels[unmapped % data_ch_count];
}

/* Timeout guard for RADIO polling */
#define RADIO_TIMEOUT 50000
static int radio_wait(volatile uint32_t *event) {
    uint32_t t = RADIO_TIMEOUT;
    while (!*event && --t) ;
    return *event != 0;
}

/* --- Radio Configuration --- */
static void radio_config_ble(void) {
    RADIO_MODE = 3; /* BLE_1MBIT */
    RADIO_PCNF0 = (1 << 8) | (8 << 0); /* S0=1 byte, LENGTH=8 bits */
    RADIO_PCNF1 = (37 << 0) |    /* MAXLEN=37 */
                  (3 << 16) |     /* BALEN=3 (4-byte base addr) */
                  (1 << 24) |     /* ENDIAN=1 (little) */
                  (1 << 25);      /* WHITEEN=1 */
    RADIO_CRCCNF = (3 << 0) | (1 << 8); /* 3-byte CRC, skip address */
    RADIO_CRCPOLY = 0x00065B;
    RADIO_TIFS = 150;
    RADIO_TXPOWER = 0; /* 0 dBm */
    RADIO_POWER = 1;
}

static void radio_set_adv_access_addr(void) {
    /* BLE advertising access address: 0x8E89BED6 */
    RADIO_BASE0 = (BLE_ADV_ACCESS_ADDR << 8) & 0xFFFFFF00;
    RADIO_PREFIX0 = (BLE_ADV_ACCESS_ADDR >> 24) & 0xFF;
    RADIO_TXADDRESS = 0;
    RADIO_RXADDRESSES = 1;
}

static void radio_set_conn_access_addr(void) {
    RADIO_BASE0 = (conn_access_addr << 8) & 0xFFFFFF00;
    RADIO_PREFIX0 = (conn_access_addr >> 24) & 0xFF;
    RADIO_TXADDRESS = 0;
    RADIO_RXADDRESSES = 1;
}

static void radio_set_channel(uint8_t ch) {
    RADIO_FREQUENCY = ble_ch_to_freq(ch);
    RADIO_DATAWHITEIV = ch;
    if (ch >= 37)
        RADIO_CRCINIT = 0x555555;
    else
        RADIO_CRCINIT = conn_crc_init;
}

/* --- Advertising --- */
static void build_adv_pdu(void) {
    /* ADV_IND PDU */
    uint8_t *p = tx_buf;
    p[0] = ADV_IND | (1 << 6); /* PDU type + TxAdd=1 (random) */

    /* AD data */
    uint8_t *ad = p + 2 + 6;
    int ad_len = 0;

    /* Flags: LE General Discoverable + BR/EDR Not Supported */
    ad[ad_len++] = 2;     /* Length */
    ad[ad_len++] = 0x01;  /* Type: Flags */
    ad[ad_len++] = 0x06;  /* Flags value */

    /* Complete Local Name: "PineTime" */
    static const char name[] = "PineTime";
    ad[ad_len++] = 1 + 8; /* Length */
    ad[ad_len++] = 0x09;  /* Type: Complete Local Name */
    for (int i = 0; i < 8; i++)
        ad[ad_len++] = name[i];

    p[1] = 6 + ad_len; /* Payload length: addr + AD */

    /* AdvA (our address, LE) */
    for (int i = 0; i < 6; i++)
        p[2 + i] = ble_addr[i];
}

static void adv_tx(void) {
    uint8_t ch = adv_channels[adv_ch_idx];
    radio_set_adv_access_addr();
    radio_set_channel(ch);

    build_adv_pdu();
    RADIO_PACKETPTR = (uint32_t)tx_buf;

    /* TX then listen for CONNECT_IND */
    RADIO_SHORTS = SHORT_READY_START | SHORT_END_DISABLE | SHORT_DISABLED_RXEN;
    RADIO_EVENTS_DISABLED = 0;
    RADIO_EVENTS_END = 0;
    RADIO_EVENTS_READY = 0;
    RADIO_TASKS_TXEN = 1;

    /* Wait for TX to complete and transition to RX */
    if (!radio_wait(&RADIO_EVENTS_END)) goto adv_done;

    /* Switch packet pointer for RX */
    RADIO_PACKETPTR = (uint32_t)rx_buf;

    /* Wait for DISABLED (TX→RX turnaround) */
    if (!radio_wait(&RADIO_EVENTS_DISABLED)) goto adv_done;
    RADIO_EVENTS_DISABLED = 0;

    /* Now in RX — wait for packet or timeout */
    RADIO_EVENTS_END = 0;
    radio_wait(&RADIO_EVENTS_END);

    if (RADIO_EVENTS_END && RADIO_EVENTS_CRCOK) {
        /* Check if CONNECT_IND */
        if ((rx_buf[0] & 0x0F) == CONNECT_IND) {
            /* Parse CONNECT_IND */
            uint8_t *ll = rx_buf + 2 + 6 + 6; /* Skip header + InitA + AdvA */
            conn_access_addr = ll[0] | (ll[1] << 8) | (ll[2] << 16) | (ll[3] << 24);
            conn_crc_init = ll[4] | (ll[5] << 8) | (ll[6] << 16);
            /* ll[7] = winSize, ll[8..9] = winOffset */
            conn_interval = ll[10] | (ll[11] << 8);
            conn_latency = ll[12] | (ll[13] << 8);
            conn_timeout = ll[14] | (ll[15] << 8);
            for (int i = 0; i < 5; i++)
                conn_ch_map[i] = ll[16 + i];
            conn_hop = ll[21] & 0x1F;
            conn_ch_idx = 0;
            conn_sn = 0;
            conn_nesn = 0;
            conn_event_count = 0;
            remap_channels();
            tx_data_ready = 0;
            ble_state = BLE_CONNECTED;

            /* Disable radio, will switch to data channel */
            RADIO_TASKS_DISABLE = 1;
            radio_wait(&RADIO_EVENTS_DISABLED);
            return;
        }
    }

adv_done:
    /* No connection — disable radio, try next channel */
    RADIO_TASKS_DISABLE = 1;
    radio_wait(&RADIO_EVENTS_DISABLED);
    RADIO_EVENTS_DISABLED = 0;

    adv_ch_idx = (adv_ch_idx + 1) % 3;
}

/* --- Data Channel --- */
static void conn_event(void) {
    uint8_t ch = next_data_channel();
    radio_set_conn_access_addr();
    radio_set_channel(ch);

    /* Send queued response from previous event, or empty ACK */
    if (tx_data_ready) {
        /* Preserve prepared response, just update SN/NESN bits */
        tx_buf[0] = (tx_buf[0] & ~0x0C) | (conn_nesn << 2) | (conn_sn << 3);
        tx_data_ready = 0;
    } else if (pending_notify) {
        /* L2CAP + ATT Notification */
        uint16_t l2cap_len = 3 + notify_len; /* opcode + handle + data */
        tx_buf[0] = 0x02 | (conn_nesn << 2) | (conn_sn << 3); /* LLID=10 (L2CAP start) */
        tx_buf[1] = 4 + l2cap_len; /* PDU length */
        tx_buf[2] = l2cap_len & 0xFF;
        tx_buf[3] = l2cap_len >> 8;
        tx_buf[4] = 0x04; /* CID: ATT */
        tx_buf[5] = 0x00;
        tx_buf[6] = 0x1B; /* ATT opcode: Handle Value Notification */
        tx_buf[7] = notify_handle_lo;
        tx_buf[8] = notify_handle_hi;
        for (int i = 0; i < notify_len; i++) tx_buf[9 + i] = notify_data[i];
        pending_notify = 0;
    } else {
        tx_buf[0] = 0x01 | (conn_nesn << 2) | (conn_sn << 3); /* Empty PDU */
        tx_buf[1] = 0;
    }

    RADIO_PACKETPTR = (uint32_t)tx_buf;
    RADIO_SHORTS = SHORT_READY_START | SHORT_END_DISABLE | SHORT_DISABLED_RXEN;
    RADIO_EVENTS_END = 0;
    RADIO_EVENTS_DISABLED = 0;
    RADIO_EVENTS_READY = 0;

    /* TX our data */
    RADIO_TASKS_TXEN = 1;
    if (!radio_wait(&RADIO_EVENTS_END)) goto conn_done;

    /* Switch to RX for peer response */
    RADIO_PACKETPTR = (uint32_t)rx_buf;
    RADIO_EVENTS_DISABLED = 0;
    if (!radio_wait(&RADIO_EVENTS_DISABLED)) goto conn_done;

    /* Wait for RX */
    RADIO_EVENTS_END = 0;
    RADIO_EVENTS_CRCOK = 0;
    radio_wait(&RADIO_EVENTS_END);

    if (RADIO_EVENTS_END && RADIO_EVENTS_CRCOK) {
        uint8_t header = rx_buf[0];
        uint8_t len = rx_buf[1];
        uint8_t llid = header & 0x03;
        uint8_t peer_nesn = (header >> 2) & 1;
        uint8_t peer_sn = (header >> 3) & 1;

        /* ACK tracking */
        if (peer_nesn != conn_sn)
            conn_sn ^= 1; /* Peer acknowledged our packet */
        if (peer_sn == conn_nesn) {
            conn_nesn ^= 1; /* We accept this packet */

            if (llid == 0x03 && len > 0) {
                /* LL Control PDU */
                uint8_t opcode = rx_buf[2];
                if (opcode == 0x0C) {
                    /* LL_VERSION_IND — respond with our version */
                    tx_buf[0] = 0x03 | (conn_nesn << 2) | (conn_sn << 3);
                    tx_buf[1] = 6;
                    tx_buf[2] = 0x0C;  /* LL_VERSION_IND */
                    tx_buf[3] = 0x09;  /* BLE 5.0 */
                    tx_buf[4] = 0xFF;  /* Company ID low */
                    tx_buf[5] = 0xFF;  /* Company ID high */
                    tx_buf[6] = 0x01;  /* Sub-version low */
                    tx_buf[7] = 0x00;  /* Sub-version high */
                    tx_data_ready = 1;
                } else if (opcode == 0x08) {
                    /* LL_FEATURE_REQ — respond with empty features */
                    tx_buf[0] = 0x03 | (conn_nesn << 2) | (conn_sn << 3);
                    tx_buf[1] = 9;
                    tx_buf[2] = 0x09; /* LL_FEATURE_RSP */
                    for (int i = 0; i < 8; i++) tx_buf[3 + i] = 0;
                    tx_data_ready = 1;
                } else if (opcode == 0x12) {
                    /* LL_PING_REQ → LL_PING_RSP */
                    tx_buf[0] = 0x03 | (conn_nesn << 2) | (conn_sn << 3);
                    tx_buf[1] = 1;
                    tx_buf[2] = 0x13;
                    tx_data_ready = 1;
                } else if (opcode == 0x16) {
                    /* LL_PHY_REQ → LL_UNKNOWN_RSP */
                    tx_buf[0] = 0x03 | (conn_nesn << 2) | (conn_sn << 3);
                    tx_buf[1] = 2;
                    tx_buf[2] = 0x07; /* LL_UNKNOWN_RSP */
                    tx_buf[3] = opcode;
                    tx_data_ready = 1;
                }
            } else if ((llid == 0x01 || llid == 0x02) && len >= 4) {
                /* L2CAP data — extract ATT */
                uint16_t l2cap_len = rx_buf[2] | (rx_buf[3] << 8);
                uint16_t cid = rx_buf[4] | (rx_buf[5] << 8);
                if (cid == 0x0004 && l2cap_len > 0) {
                    /* ATT */
                    uint8_t att_resp[36];
                    uint16_t att_resp_len = 0;
                    ble_services_handle_att(&rx_buf[6], l2cap_len, att_resp, &att_resp_len);
                    if (att_resp_len > 0) {
                        uint16_t pdu_len = 4 + att_resp_len;
                        tx_buf[0] = 0x02 | (conn_nesn << 2) | (conn_sn << 3);
                        tx_buf[1] = pdu_len;
                        tx_buf[2] = att_resp_len & 0xFF;
                        tx_buf[3] = att_resp_len >> 8;
                        tx_buf[4] = 0x04; /* CID: ATT */
                        tx_buf[5] = 0x00;
                        for (int i = 0; i < att_resp_len; i++) tx_buf[6 + i] = att_resp[i];
                        tx_data_ready = 1;
                    }
                }
            }
        }
    }

conn_done:
    /* Disable */
    RADIO_TASKS_DISABLE = 1;
    radio_wait(&RADIO_EVENTS_DISABLED);
    RADIO_EVENTS_DISABLED = 0;

    conn_event_count++;
}

/* --- Public API --- */
void ble_init(void) {
    ble_state = BLE_OFF;
    adv_ch_idx = 0;
    pending_notify = 0;
    radio_config_ble();
    ble_services_init();
}

void ble_start_advertising(void) {
    ble_state = BLE_ADVERTISING;
    adv_ch_idx = 0;
}

void ble_handle(void) {
    switch (ble_state) {
    case BLE_ADVERTISING:
        adv_tx();
        break;
    case BLE_CONNECTED:
        conn_event();
        break;
    case BLE_OFF:
        break;
    }
}

uint8_t ble_is_connected(void) {
    return ble_state == BLE_CONNECTED;
}

void ble_notify(uint16_t handle, const uint8_t *data, uint8_t len) {
    if (ble_state != BLE_CONNECTED) return;
    if (len > 20) len = 20;
    notify_handle_lo = handle & 0xFF;
    notify_handle_hi = handle >> 8;
    for (int i = 0; i < len; i++) notify_data[i] = data[i];
    notify_len = len;
    pending_notify = 1;
}
