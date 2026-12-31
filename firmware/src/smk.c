/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 lanmower */
#include "fm1_cc.h"
#include "build_options.h"
#define MELODEE_FLASH 1
#define MELODEE_OTA 1
#define MELODEE_OTA_DRYRUN 0
#define MELODEE_USB_AUDIO 1
#define MELODEE_USB_HOST 0
#define MELODEE_CDC 0
#define MELODEE_UART 0
#define MELODEE_BLE_EDITOR 0
#define MELODEE_MIDI_THRU 0
#ifndef MELODEE_BLE
#define MELODEE_BLE 1
#endif
#ifndef MELODEE_WIFI
#define MELODEE_WIFI 0
#endif
#if MELODEE_WIFI && !MELODEE_BLE
#error "MELODEE_WIFI needs MELODEE_BLE: the radio starts with Bluetooth"
#endif
#ifndef MELODEE_ID
#define MELODEE_ID SMK_MODEL "_900"
#endif
#ifndef MELODEE_VERSION
#define MELODEE_VERSION "dev"
#endif
#define MELODEE_RES
#define RES_OK() 1
#ifndef HALF_FRAMES
#define HALF_FRAMES 32u
#endif
#define CTL 32u
#define FS 44100u
#define INSTRUMENT_ON_KEYBOARD 1
#define ZEROED_AT_START ".late"
#define SND_RARE __attribute__((noinline, section(".text.rare")))

#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_power.h"
#include "fm1_clock.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_cache.h"
#include "fm1_multicore.h"
#include "audio_profile.h"
#define FM1_INPUT_PROFILE_START(name) AP_START(name)
#define FM1_INPUT_PROFILE_END(id, name) AP_END(id, name)
#include "../../instrument/controls/reading.h"
static encoder_t smk_knob[8];
static int32_t smk_turned[8];
#define SMK_KNOB_FRAME(e, contacts) (smk_turned[e] += encoder_turn(&smk_knob[e], ((contacts) & 1u) << 1 | (contacts) >> 1, fm1_ticks() / FM1_TICKS_PER_US))
#include "smk_input.h"
#include "smk_door.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_lcd_hw.h"
#include "libc.c"
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#include "lcd.c"
#include "smk_uart_tx.h"
#define SMO_SECTION __attribute__((section(ZEROED_AT_START), aligned(4)))
#include "smk_midi_out.h"
#define MIDI_TIME_NOW() fm1_ticks()
#define MIDI_TICKS_PER_MS (1000u * FM1_TICKS_PER_US)
#include "midi_ble.h"
static int16_t usb_tracks[1] __attribute__((section(".pool"), aligned(4)));
#define UA_TRACKS_MEMORY(bytes) ((bytes) ? (int16_t *)0 : usb_tracks)

static volatile uint32_t fm1_ms;
static uint8_t fm1_power_ready;
#define BOOTGUARD_MAGIC 0x42475244u
struct { uint32_t magic, failed, pending, plain; } bootguard __attribute__((section(".noinit")));
#if MELODEE_WIFI
enum { WIFI_ARMED = 0x57494649u, WIFI_STATUS_ROW = 216 };
static uint32_t wifi_armed __attribute__((section(".noinit")));
static inline void reset_intended(void) { bootguard.pending = 0; wifi_armed = 0; }
#else
static inline void reset_intended(void) { bootguard.pending = 0; }
#endif

static void sysex_heard(uint32_t port, uint8_t byte);
#define SYSEX_HEARD(port, byte) sysex_heard((port), (byte))
#include "usb.c"
#include "midi_ble.c"

static struct { uint32_t since, held_since, deaf_until; uint8_t asks, let_go, notice, agreed; } question;
#define SND_TABLE __attribute__((section(".low"), aligned(4)))
#include "instrument.c"
#include "../../instrument/screen/screen.h"
#include "../../instrument/screen/player.h"
#include "../../instrument/screen/far.h"
#include "../../instrument/screen/shown.h"

extern uint8_t _ustack_top[], _cpu1_stacks_lo[], _cpu1_stacks_hi[], _app_xip_end[];
extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _dsp_start[], _dsp_end[], _dsp_load[], _dt_start[], _dt_end[], _dt_load[];
extern uint32_t _audio_start[], _audio_end[], _audio_load[];
extern uint32_t _audio_scratch_start[], _audio_scratch_end[], _low_start[], _low_end[], _late_start[], _late_end[], _pool_start[], _pool_end[], _rt_start[], _rt_end[], _rt_load[];
extern uint8_t _resource_start[];
__attribute__((used)) static const volatile uint32_t res_want[3] = {0x544E5752u, 0u, 0u};
__attribute__((used)) static const volatile uint32_t smkx_want[3] = {0x54575853u, 0u, 0u};

enum { HALF_WORDS = HALF_FRAMES * 2u, OUT_SHIFT = 1, FRAME_TICKS = 544, HALF_TICKS = (uint32_t)((uint64_t)HALF_FRAMES * 24000000u / FS), OPENS_IN = 1024 };
static int32_t sound_out[2u * HALF_WORDS] __attribute__((aligned(32)));
volatile uint32_t fm1_audio_irq_start_ticks, fm1_audio_irq_elapsed_ticks;
static volatile uint8_t sound_runs, sound_heard;
static uint32_t sound_opened;
volatile struct { uint32_t halves, late, most, nested; } smk_sound __attribute__((used));

static __attribute__((noinline)) void store_turn(void), lights_turn(void), shown_turn(void), pairing_brings(void), view_start(void), instrument_wakes(void);

static void audio_block(int32_t *out, uint32_t n)
{
    instrument_block(out, n);
    uint32_t routed = inputs_routed;
    if (routed) memset(inputs_heard, 0, sizeof inputs_heard);
    fm1_irq_off();
    if (usb.up && usb.config && !usb.suspended) ua_audio(routed ? inputs_heard : out, routed ? out : 0, n, 4096u);
    fm1_irq_on();
    for (uint32_t i = 0; routed && i < 2u * n; i++) if (!(routed >> (i & 1u) & 1u)) out[i] = ua_clip24(out[i] + inputs_heard[i]);
    for (uint32_t i = 0; i < 2u * n; i++) out[i] >>= OUT_SHIFT;
    if (sound_opened == OPENS_IN) return;
    for (uint32_t i = 0; i < n; i++) {
        out[2u * i] = (out[2u * i] >> 10) * (int32_t)sound_opened;
        out[2u * i + 1u] = (out[2u * i + 1u] >> 10) * (int32_t)sound_opened;
        if (sound_heard && sound_opened < OPENS_IN) sound_opened++;
    }
}

static uint32_t halves_passed(uint32_t ticks, uint32_t turned)
{
    uint32_t whole = ticks / HALF_TICKS;
    return whole + ((whole ^ turned) & 1u);
}

static uint32_t halves_late(uint32_t half, uint32_t begun, uint32_t ended, uint32_t half_after)
{
    static uint32_t last_half, last_begun;
    uint32_t passed = smk_sound.halves ? halves_passed(begun - last_begun, half ^ last_half) : 1u, late = passed ? passed - 1u : 0u;
    last_half = half;
    last_begun = begun;
    return late + (halves_passed(ended - begun, half ^ half_after) != 0u);
}

void fm1_alnk0_irq(void)
{
    sound_runs = 1;
    uint32_t pending = fm1_audio_pending(), begun = fm1_ticks();
    fm1_audio_ack_aux(pending);
    if (pending & FM1_AUDIO_HALF) {
        uint32_t half = fm1_audio_free_half();
        audio_worker_check();
        for (uint32_t at = 0; at < HALF_FRAMES; at += CTL) audio_block(&sound_out[half * HALF_WORDS + 2u * at], CTL);
        fm1_audio_ack_half();
        smk_sound.late += halves_late(half, begun, fm1_ticks(), fm1_audio_free_half());
        smk_sound.halves++;
        uint32_t took = fm1_ticks() - begun;
        if (took > smk_sound.most) smk_sound.most = took;
    }
    sound_runs = 0;
}
extern void isr_alnk0(void);

void fm1_timer5_irq(void)
{
    static uint32_t turn, last, rest, last_usb, usb_due;
    uint32_t now = fm1_ticks();
    fm1_timer5_ack();
    fm1_input_tick();
    smo_tick();
    rest += now - last;
    last = now;
    while (rest >= 1000u * FM1_TICKS_PER_US) { rest -= 1000u * FM1_TICKS_PER_US; fm1_ms++; }
    if (++turn >= FM1_TICK_HZ / 2000u) { turn = 0; usb_due = 1; }
    if (now - last_usb >= 250u * FM1_TICKS_PER_US) { last_usb = now; usb_serving(1); ua_service(); usb_serving(0); }
    if (sound_runs) { smk_sound.nested += fm1_ticks() - now; return; }
    mel_ble_drain();
    if (usb_due) { usb_due = 0; usb_serving(1); usb_poll(); usb_serving(0); }
}
extern void isr_timer5(void);

#include "fm1_flash.h"
static uint8_t flash_ok;

static int st_read(uint32_t from, void *to, uint32_t n)
{
    for (uint8_t *d = to; n;) {
        uint32_t k = n > 256u ? 256u : n, ie = irq_save();
        int wrong = FL_FAR(fl_read_ram)(from, d, k);
        irq_restore(ie);
        if (wrong) return wrong;
        from += k; d += k; n -= k;
    }
    return 0;
}

static void audio_silence(void) { for (uint32_t i = 0; i < 2u * HALF_WORDS; i++) sound_out[i] = 0; }

static int mel_ble_flash_read(void *context, uint32_t from, uint8_t *to, uint32_t n)
{
    (void)context;
    return from > 0x100000u || n > 0x100000u - from ? -1 : st_read(from, to, n);
}

static void mel_ble_radio_start(const struct ble_rf_trims *trims)
{
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    audio_silence();
    ble_hw_wl82_start(trims);
    fm1_icfg_set(ie);
}

static uint16_t strip[240u * 24u] __attribute__((section(ZEROED_AT_START), aligned(4)));

static void say(const char *text, uint32_t row)
{
    scr_canvas_t to = {strip, 0, 0, 240, 24};
    lcd_sync();
    scr_fill(&to, 0, 0, 240, 24, SCR_GROUND);
    scr_write_text(&to, 240, text, SCR_FACE_TEXT, 1, 12, SCR_INK);
    lcd_blit(0, row, 240, 24, strip);
    lcd_sync();
}

#if MELODEE_WIFI
static uint8_t wifi_ota_scratch[0x800] __attribute__((section(ZEROED_AT_START), aligned(4)));
#define OTA_SCRATCH wifi_ota_scratch
#endif
#include "ota.c"

_Static_assert(PLACES_FROM == FL_GAP_LO && PLACES_FROM + PLACE_SECTORS * SECTOR_BYTES == FL_GAP_HI, "STORE keeps to its own sectors");
static writer_t store_writer __attribute__((section(ZEROED_AT_START), aligned(4)));
static uint8_t store_may;
static int view_turn(void);
static void screen_turn(int seen);
static int places_read(void *self, uint32_t from, void *to, uint32_t n) { (void)self; memcpy(to, fm1_xip_ptr(from), n); return 0; }
static int places_erase(void *self, uint32_t sector)
{
    uint32_t took;
    (void)self;
    return store_may && FL_IN(sector, SECTOR_BYTES, FL_GAP_LO, FL_GAP_HI) ? fl_erase4k(sector, &took) : -8;
}
static int places_write(void *self, uint32_t to, const void *from, uint32_t n) { (void)self; return store_may && FL_IN(to, n, FL_GAP_LO, FL_GAP_HI) ? fl_write(to, from, n) : -8; }
static int places_rest(void *self) { (void)self; fm1_wdt_feed(); mel_ble_poll(); return 0; }
static const flash_t STORE_FLASH = {0, places_read, places_erase, places_write, places_rest};

typedef struct { uint8_t valid, flags, addr[6], bond[sizeof mb_saved.bond], dev[sizeof mb_saved.dev]; } pairing_t;
static struct { pairing_t kept; uint32_t seen, written_ms; uint8_t writes; } pairing;
enum { PAIRINGS_A_START = 4, PAIRING_REST_MS = 10000, HANDS_OFF_MS = 5000, QUIET_BLOCKS = REST_BLOCKS + 4, QUIET_MS = 100 };

static pairing_t pairing_now(void)
{
    uint32_t ie = fm1_icfg();
    fm1_irq_off();
    pairing_t p = {.valid = mb_saved.valid};
    memcpy(p.addr, mb_saved.addr, sizeof p.addr);
    memcpy(p.bond, mb_saved.bond, sizeof p.bond);
    memcpy(p.dev, mb_saved.dev, sizeof p.dev);
    fm1_icfg_set(ie);
    return p;
}

static void pairing_brings(void)
{
    raw_t to = {(uint8_t *)&pairing.kept, sizeof pairing.kept};
    if (!raw_reads(&instrument.places, &STORE_FLASH, PLACE_PAIRING, HOLDS_PAIRING, to)) { memset(&pairing.kept, 0, sizeof pairing.kept); return; }
    mb_saved.valid = pairing.kept.valid;
    memcpy(mb_saved.addr, pairing.kept.addr, sizeof pairing.kept.addr);
    memcpy(mb_saved.bond, pairing.kept.bond, sizeof pairing.kept.bond);
    memcpy(mb_saved.dev, pairing.kept.dev, sizeof pairing.kept.dev);
}

static int pairing_waits(void)
{
    if (mb_revision == pairing.seen || pairing.writes >= PAIRINGS_A_START) return 0;
    if (pairing.writes && fm1_ms - pairing.written_ms < PAIRING_REST_MS) return 0;
    if (instrument.store.state != STORE_CLOSED || instrument.bring.state != BRING_NONE || something_sounds(&instrument) || !untouched_for(&instrument, HANDS_OFF_MS)) return 0;
    pairing.seen = mb_revision;
    pairing_t now = pairing_now();
    uint32_t differs = 0;
    for (uint32_t n = 0; n < sizeof now; n++) differs |= ((uint8_t *)&now)[n] ^ ((uint8_t *)&pairing.kept)[n];
    return differs && (now.bond[0] == 0xB5u || mb.store.dev.info & BLE_DEV_BONDED || pairing.kept.valid);
}

static int sound_rests(void)
{
    uint32_t blocks = smk_sound.halves, since = fm1_ticks();
    instrument_rests = 1;
    while (smk_sound.halves - blocks < QUIET_BLOCKS) if (fm1_ticks() - since >= QUIET_MS * 1000u * FM1_TICKS_PER_US) return 0;
    return 1;
}

static void store_turn(void)
{
    if (instrument.bring.state == BRING_ASKED) bring_reads(&instrument, &STORE_FLASH);
    store_weighs(&instrument, &store_writer);
    int stores = instrument.store.state == STORE_WRITES, pairs = !stores && pairing_waits();
    if (!stores && !pairs) return;
    if (stores) for (uint32_t since = fm1_ms; fm1_ms - since < 60u;) screen_turn(view_turn());
    store_may = (uint8_t)(sound_rests() && flash_ok);
    if (stores) store_writes(&instrument, store_may ? &STORE_FLASH : 0, &store_writer);
    else if (store_may) {
        pairing_t now = pairing_now();
        raw_t from = {(uint8_t *)&now, sizeof now};
        if (places_put(&instrument.places, &STORE_FLASH, &store_writer, PLACE_PAIRING, HOLDS_PAIRING, (const uint8_t[4]){0}, raw_says, &from) == PUT_DONE) pairing.kept = now;
        pairing.writes++;
        pairing.written_ms = fm1_ms;
    }
    store_may = 0;
    __asm__ volatile("" ::: "memory");
    instrument_rests = 0;
}

static uint32_t ota_now_ms(void) { return fm1_ms; }
static void ota_idle(void) { fm1_wdt_feed(); }
static int ota_inside(uint32_t from, uint32_t n) { return FL_IN(from, n, OTA_AREA, OTA_AREA + OTA_AREA_LEN); }
static int ota_erase(uint32_t from)
{
    uint32_t took;
    if (!ota_inside(from, 0x1000u) || (from & 0xFFFu)) return -8;
    audio_silence();
    return fl_erase4k(from, &took);
}
static int ota_prog(uint32_t from, const void *what, uint32_t n) { return ota_inside(from, n) ? fl_write(from, what, n) : -8; }
static int ota_fread(uint32_t from, void *to, uint32_t n) { return st_read(from, to, n); }
static void ota_told(void) { for (uint32_t i = 0; i < 80u; i++) { fm1_wdt_feed(); fm1_delay_ms(100); } }
static void ota_show(uint32_t step, int32_t code)
{
    static const char *const STEP[6] = {"", "PACKAGE", "CHECK", "LOADER", "CONFIRM", "WRITING, KEEP IT ON"};
    lcd_fill(0, 0, 240, 240, 0);
    say("UPDATE", 80);
    say(step < 6u ? STEP[step] : code == 1 ? "TRIED, NOTHING WRITTEN" : code == OTA_E_KEPT ? "CALIBRATION CHANGED" : code == OTA_E_UNREAD ? "CALIBRATION NOT READ" : "FAILED, NOTHING CHANGED", 120);
    if (step >= 6u && code == OTA_E_MAKERS) {
        say("THE MAKER'S FIRMWARE", 150);
        say("GOES BACK ONLY WITH", 170);
        say("YOUR BACKUP AND", 190);
        say("RESTORE-STOCK", 210);
        ota_told();
    } else if (step >= 6u && code == OTA_E_KEPT) {
        say("NOTHING IS INSTALLED", 150);
        say("DO NOT SWITCH OFF", 170);
        say("MAKE A BACKUP, THEN", 190);
        say("PUT THE OLD ONE BACK", 210);
        ota_told();
    } else if (step >= 6u) fm1_delay_ms(1500);
}
static void ota_commit(const uint8_t *record)
{
    reset_intended();
    usb_detach();
    fm1_delay_ms(30);
    fm1_enter_update(record);
}

static void fm1_core1_retired(void) { fm1_core1_bar_set(); }

static void fm1_fault(const fm1_crash_t *c)
{
    static const char HEX[17] = "0123456789ABCDEF";
    const uint32_t what[4] = {c->vec, c->pc, c->rets, c->emu};
    if (audio_worker_online) fm1_core1_bar_set();
    fm1_audio_stop();
    lcd_fill(0, 0, 240, 240, 0);
    say("STOPPED", 40);
    for (uint32_t i = 0; i < 4u; i++) {
        char text[9];
        for (uint32_t k = 0; k < 8u; k++) text[k] = HEX[what[i] >> (28u - 4u * k) & 15u];
        text[8] = 0;
        say(text, 80u + 28u * i);
    }
    for (uint32_t since = fm1_ticks(); fm1_ticks() - since < 4000u * 1000u * FM1_TICKS_PER_US;) ;
    fm1_reboot();
}

typedef struct { uint32_t calibrated, watchdog, skipped; } smk_start_t;
volatile smk_start_t smk_start __attribute__((used));
static screen_t screen __attribute__((section(ZEROED_AT_START), aligned(4)));
static screen_view_t view;
screen_shown_t shown __attribute__((used, section(ZEROED_AT_START)));

static void view_start(void)
{
    static const int32_t VALUES[12] = {0, 0, 8192, 8192, 4096, 0, 8192, 8192, 12288, 12288, 12288, 8192};
    memset(&view, 0, sizeof view);
    view.tempo = 1240;
    view.take = view.touched = view.erases = SCR_NOBODY;
    view.sound = "ROUND";
    view.family = "BASS";
    view.flags = "";
    view.page = PAGE_FIXED;
    memcpy(view.value, VALUES, sizeof VALUES);
    memcpy(view.base, VALUES, sizeof VALUES);
    screen_start(&screen);
    screen_shown(&view, &shown);
}

static screen_live_t live;
static screen_far_t far_shown __attribute__((section(ZEROED_AT_START)));

static void lights_turn(void)
{
    static uint32_t sent_ms;
    static uint16_t pads_seen;
    colour_t pad[PAD_COUNT];
    uint8_t lit[BUTTON_COUNT];
    uint16_t pads = *(volatile uint16_t *)&instrument.pads;
    int touched = pads != pads_seen;
    pads_seen = pads;
    lights_buttons(&instrument, &view, lit);
    fm1_led_share(lights_share(&instrument));
    for (uint32_t b = 0; b < BUTTON_COUNT; b++) fm1_led[b] = lit[b] == BRIGHT ? 1u : lit[b] == FAINT ? 2u : 0u;
    lights_pads(&instrument, &view, pad);
    for (uint32_t p = 0; p < PAD_COUNT; p++) padled_set(p, pad[p].red, pad[p].green, pad[p].blue);
    if (!padled_dirty || (!touched && fm1_ms - sent_ms < 50u)) return;
    sent_ms = fm1_ms;
    padled_flush();
}

enum { VIEW_MS = 8 };
static int view_turn(void)
{
    static uint32_t turns, seen, seen_ms;
    uint32_t turned = *(volatile uint32_t *)&instrument.turns, revision = *(volatile uint32_t *)&instrument.revision + *(volatile uint32_t *)&instrument.far.revision;
    if (turned == turns && revision == seen && fm1_ms - seen_ms < VIEW_MS) return 0;
    seen = revision;
    seen_ms = fm1_ms;
    if (turned != turns) { turns = turned; screen_touch(&live, instrument.turned, fm1_ms); }
    screen_player(&live, &instrument, fm1_ms, &view);
    screen_far(&far_shown, &instrument.far, view.held ? controls_hold(&instrument.controls) : NO_HOLD, fm1_ms, &view);
    view.warns = scr_warns(flash_ok, smk_trim_ok, (int)smk_start.watchdog, (int)smk_start.skipped);
    return 1;
}

volatile struct { uint32_t took, most; } shown_cost __attribute__((used));

volatile uint32_t moves_running __attribute__((used));
static void shown_turn(void)
{
    static uint32_t shown_ms;
    if (fm1_ms - shown_ms < 50u) return;
    shown_ms = fm1_ms;
    uint32_t running = 0;
    for (uint32_t n = 0; n < LINE_COUNT; n++) running += line_runs(&instrument.lines.line[n]) != 0;
    moves_running = running;
    uint32_t begun = fm1_ticks();
    screen_shown(&view, &shown);
    shown_cost.took = fm1_ticks() - begun;
    if (shown_cost.took > shown_cost.most) shown_cost.most = shown_cost.took;
}

static void screen_turn(int seen)
{
    static uint8_t drawing;
    screen_rect_t at;
    static uint32_t half;
    _Static_assert(sizeof strip >= 2u * SCR_PIXELS * sizeof(uint16_t), "one piece on the wire, one being drawn");
    uint16_t *piece = strip + half * SCR_PIXELS;
    if (!seen && !drawing) return;
    view.now_ms = fm1_ms;
    drawing = (uint8_t)(screen_next(&screen, &view, &at, piece) != 0);
    if (!drawing) return;
#if MELODEE_WIFI
    if (at.y >= WIFI_STATUS_ROW) return;
#endif
    lcd_blit(at.x, at.y, at.w, at.h, piece);
    half ^= 1u;
}

enum { YES_BUTTONS = 1u << 0 | 1u << 17, ASK_MS = 15000, YES_MS = 1000, DEAF_MS = 5000, TOLD_MS = 2000 };

static void question_ends(uint32_t deaf_ms)
{
    usb.ota_req = usb.uboot_req = 0;
    question.asks = question.notice = 0;
    question.deaf_until = fm1_ms + deaf_ms;
    lcd_fill(0, 0, 240, 240, 0);
    screen_start(&screen);
}

static int question_stands(void)
{
    uint32_t down = fm1_in.buttons;
    if (question.notice) {
        if (fm1_ms - question.since >= TOLD_MS) question_ends(DEAF_MS);
        return question.notice;
    }
    if (!question.asks) {
        if (!usb.ota_req && !usb.uboot_req) return 0;
        if ((int32_t)(fm1_ms - question.deaf_until) < 0) { usb.ota_req = usb.uboot_req = 0; return 0; }
        question.since = question.held_since = fm1_ms;
        question.let_go = question.agreed = 0;
        lcd_fill(0, 0, 240, 240, 0);
        say(usb.ota_req ? "UPDATE?" : "USB DOWNLOAD MODE?", 40);
        say("ASKED FOR OVER USB", 70);
        if (instrument_plays()) {
            say("STOP THE LOOPS FIRST", 120);
            question.notice = 1;
            return 1;
        }
        say("YES: HOLD", 120);
        say("KNOB BANK AND REC", 145);
        say("NO: WAIT", 190);
        question.asks = 1;
        return 1;
    }
    question.let_go |= !down;
    if (!question.let_go || down != YES_BUTTONS) question.held_since = fm1_ms;
    if (fm1_ms - question.since >= ASK_MS || instrument_plays()) { question_ends(DEAF_MS); return 0; }
    if (!question.agreed) {
        if (fm1_ms - question.held_since < YES_MS) return 1;
        question.agreed = 1;
        lcd_fill(0, 0, 240, 240, 0);
        say("LET GO OF THE BUTTONS", 120);
    }
    if (down) return 1;
    if (usb.ota_req) {
        if (flash_ok) ota_session();
        question_ends(0);
        return 0;
    }
    audio_silence();
    fm1_audio_stop();
    usb_detach();
    fm1_delay_ms(30);
    reset_intended();
    fm1_enter_uboot();
    return 1;
}

static void half_started_twice(void)
{
    say("TWO STARTS FAILED", 60);
    say("USB DOWNLOAD MODE", 90);
    say("RESTORE OR UPDATE", 140);
    say("FROM THE COMPUTER", 170);
    fm1_delay_ms(3000);
    bootguard.failed = bootguard.pending = 0;
    fm1_enter_uboot();
}

static void instrument_wakes(void)
{
    places_t kept = instrument.places;
    instrument_start();
    instrument.places = kept;
    if (!bootguard.failed && !bootguard.plain) start_brings(&instrument, &STORE_FLASH);
}

#if MELODEE_WIFI
#include "smk_wifi.c"
#endif

static void fm1_main(void)
{
    fm1__pc_out(6, 0);
    (void)res_want[0];
    (void)smkx_want[0];
    lcd_init();
    lcd_fill(0, 0, 240, 240, 0);
    if (bootguard.failed == 2u) half_started_twice();
    fl_plain_window_init();
    flash_ok = FL_JEDEC_OK(FL_FAR(fl_jedec_ram)());
    mb_saved.magic = MEL_BLE_MAGIC;
    mb_saved.flags = MB_VISIBLE | MB_RADIO;
    places_find(&instrument.places, &STORE_FLASH);
    pairing_brings();
    mel_ble_boot();
    if (flash_ok) ota_boot_cleanup();
    fm1_input_init();
    fm1_adc_init();
    if (flash_ok) smk_trim_load(fm1_xip_ptr(SMK_TRIM_FLASH));
    smk_start.calibrated = smk_trim_ok;
    smk_start.skipped = bootguard.failed != 0;
    smk_start.watchdog = (uint32_t)(fm1_wdt_arm(0x0D) || fm1_wdt_arm(0x0D));
    if (fm1_core1_boot_allowed(fm1_power_ready, bootguard.failed)) fm1_multicore_start();
    fm1_guard_enable(FM1_GUARD_PC);
    instrument_wakes();
    audio_silence();
    fm1_audio_init(sound_out, HALF_WORDS, isr_alnk0, 3);
    usb_start();
    smk_uart1_tx_init();
    fm1_timer5_start(isr_timer5, 4);
    fm1_guard_lock_top();
    fm1_irq_enable_all();
    view_start();
    uint32_t muted = fm1_ms;
    (void)mel_ble_set(1);
    while (fm1_ms - muted < 400u) fm1_wdt_feed();
    fm1_audio_unmute();
    sound_heard = 1;
    for (;;) {
        fm1_wdt_feed();
        usb_retry(fm1_ms);
        (void)ua_off_apply(fm1_ms);
        if (fm1_ms > 30000u && bootguard.pending) bootguard.pending = bootguard.failed = 0;
        mel_ble_poll();
#if MELODEE_WIFI
        wifi_session();
#endif
        ota_service();
        int seen = view_turn();
        shown_turn();
#if MELODEE_WIFI
        wifi_service();
#endif
        store_turn();
        if (seen) lights_turn();
#if MELODEE_WIFI
        wifi_service();
#endif
        if (!question_stands()) screen_turn(seen);
#if MELODEE_WIFI
        wifi_status();
#endif
    }
}

#include "boot_lzma.h"
_Static_assert(BOOT_LZMA_PROBS * 2u <= 29u * 1024u, "the boot decoder's tables fit behind the pool");
#define STACK_PAINT 0xA5C3A5C3u
static void stack_paint(uint32_t *from, uint32_t *to) { while (from < to) *from++ = STACK_PAINT; }

static __attribute__((noinline)) void boot_images(void)
{
    const uint32_t *rec = _rt_load;
    uint32_t audio = (uint32_t)((uintptr_t)_audio_end - (uintptr_t)_audio_start);
    uint32_t bytes = audio + (uint32_t)((uintptr_t)_dt_end - (uintptr_t)_dt_start) +
                     (uint32_t)((uintptr_t)_data_end - (uintptr_t)_data_start) +
                     (uint32_t)((uintptr_t)_rt_end - (uintptr_t)_rt_start) +
                     (uint32_t)((uintptr_t)_dsp_end - (uintptr_t)_dsp_start), packed;
    uint32_t *unpack = _audio_end - bytes / 4u;
    const uint32_t *at = unpack;
    if ((uintptr_t)(rec + 4) > (uintptr_t)_app_xip_end || rec[0] != BOOT_LZMA_MAGIC || rec[2] != bytes || rec[3] != 0)
        fm1_enter_uboot();
    packed = rec[1];
    if (packed > (uintptr_t)_app_xip_end - (uintptr_t)(rec + 4) ||
        !boot_lzma((uint8_t *)unpack, bytes, (const uint8_t *)(rec + 4), packed, (uint16_t *)_resource_start))
        fm1_enter_uboot();
    at = boot_take(_dt_start, _dt_end, at);
    boot_undelta(_dt_start, _dt_end);
    at = boot_take(_data_start, _data_end, at);
    at = boot_take(_rt_start, _rt_end, at);
    (void)boot_take(_dsp_start, _dsp_end, at);
    boot_uncall((uint8_t *)_audio_start, audio);
}
enum { RESET_POWER = 0x03, RESET_WATCHDOG_OR_SOFT = 0x44, RESET_SOFT = 0x20 };
static int power_was_away(uint32_t p3, uint32_t src) { return (p3 & RESET_POWER) && !(p3 & RESET_WATCHDOG_OR_SOFT) && !(src & RESET_SOFT); }

enum { WDT_CARRY = 0x57445452, RESET_WATCHDOG = 0x04 };
static uint32_t wdt_carry __attribute__((section(".noinit")));

void fm1_cstart(void)
{
    uint32_t *s, *d, p3, src, wdt;
    fm1_time_init();
    fm1_reset_reason();
    p3 = fm1_boot.p3_rst;
    if ((p3 & RESET_WATCHDOG) && wdt_carry != WDT_CARRY) {
        wdt_carry = WDT_CARRY;
        fm1_reboot();
    }
    if (wdt_carry == WDT_CARRY) {
        wdt_carry = 0;
        p3 |= RESET_WATCHDOG;
    }
    src = fm1_boot.rst_src;
    wdt = fm1_boot.wdt_con;
    fm1_wdt_arm(0x0D);
    fm1_core1_stop();
    if (bootguard.magic != BOOTGUARD_MAGIC) {
        bootguard.magic = BOOTGUARD_MAGIC;
        bootguard.failed = 0;
        bootguard.pending = 0;
    }
    if (bootguard.pending && !power_was_away(p3, src))
        bootguard.failed++;
    bootguard.pending = 1;
    if (bootguard.failed > 2u) {
        bootguard.failed = 0;
        bootguard.pending = 0;
        fm1_enter_uboot();
    }
    if (door_held()) {
        bootguard.failed = bootguard.pending = 0;
        fm1_enter_uboot();
    }
    bootguard.plain = (uint32_t)door_button(SMK_BTNC[SMK_BTN_LEFT]);
#if MELODEE_WIFI
    if (power_was_away(p3, src)) wifi_armed = 0;
#endif
    fm1_irq_init();
    {
        uint32_t here;
        stack_paint((uint32_t *)_ustack_lo, (uint32_t *)((uintptr_t)&here & ~3u) - 64);
        stack_paint((uint32_t *)_sstack_lo, (uint32_t *)_sstack_top);
        stack_paint((uint32_t *)_cpu1_stacks_lo, (uint32_t *)_cpu1_stacks_hi);
    }
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    if (_rt_load[0] == BOOT_LZMA_MAGIC) {
        boot_images();
    } else {
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;
    for (s = _dsp_load, d = _dsp_start; d < _dsp_end; s++, d++)
        *d = *s;
    for (s = _dt_load, d = _dt_start; d < _dt_end; s++, d++)
        *d = *s;
    for (s = _audio_load, d = _audio_start; d < _audio_end; s++, d++)
        *d = *s;
    }
    for (d = _pool_start; d < _pool_end; d++)
        *d = 0;
    for (d = _low_start; d < _low_end; d++)
        *d = 0;
    for (d = _late_start; d < _late_end; d++)
        *d = 0;
    for (d = _audio_scratch_start; d < _audio_scratch_end; d++)
        *d = 0;
    fm1_code_sync();
    fm1_mailbox_clear();
    fm1_power_ready = (uint8_t)fm1_power_init();
#if !MELODEE_CORE1_FALLBACK
    if (!fm1_power_ready) fm1_core1_failure();
#endif
#if MELODEE_CACHE_RAM
    {
        void (*volatile init)(uint32_t) = fm1_cache_init;
        init(bootguard.failed);
    }
#endif
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS
#if !MELODEE_DUAL_CORE
                     | FM1_GUARD_PC
#endif
                     );
    fm1_boot.p3_rst = (uint8_t)p3;
    fm1_boot.rst_src = src;
    fm1_boot.wdt_con = (uint8_t)wdt;
    fm1_main();
    for (;;)
        ;
}
