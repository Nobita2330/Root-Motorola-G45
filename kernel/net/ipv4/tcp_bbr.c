#include <linux/module.h>
#include <net/tcp.h>
#include <linux/inet_diag.h>
#include <linux/inet.h>
#include <linux/random.h>

#define BW_SCALE 24
#define BW_UNIT (1 << BW_SCALE)
#define BBR_SCALE 8
#define BBR_UNIT (1 << BBR_SCALE)

static unsigned int bbr_version __read_mostly = 3;
module_param_named(version, bbr_version, uint, 0444);
MODULE_PARM_DESC(version, "BBR congestion control version");

enum bbr_mode { BBR_STARTUP, BBR_DRAIN, BBR_PROBE_BW, BBR_PROBE_RTT };
enum bbr_ack_phase { BBR_ACKS_INIT, BBR_ACKS_REFILLING, BBR_ACKS_PROBE_STARTING, BBR_ACKS_PROBE_FEEDBACK, BBR_ACKS_PROBE_STOPPING };

struct bbr {
    u32 min_rtt_us, min_rtt_stamp, probe_rtt_done_stamp, probe_rtt_min_us, probe_rtt_min_stamp, next_rtt_delivered;
    u64 cycle_mstamp;
    u32 mode:3, prev_ca_state:3, packet_conservation:1, round_start:1, idle_restart:1, probe_rtt_round_done:1,
        cycle_idx:3, has_seen_rtt:1, bw_probe_up_rounds:5, try_fast_path:1, full_bw_reached:1, full_bw_now:1,
        ack_phase:3, loss_in_round:1, ecn_in_round:1, backoff_cnt:5;
    u32 pacing_gain:10, cwnd_gain:10, full_bw_cnt:3, bw_probe_up_cnt:9;
    u32 prior_cwnd, full_bw, bw_latest, bw_lo, bw_hi[2], inflight_latest, inflight_lo, inflight_hi;
    u32 bw_probe_up_acks, probe_wait_us, ack_epoch_mstamp;
    u16 extra_acked[2];
    u32 extra_acked_win_rtts:5, extra_acked_win_idx:1, ack_epoch_acked:20, bw_probe_samples:1, unused_b:5;
};

enum bbr_bw_probe_phase { BBR_BW_PROBE_UP = 0, BBR_BW_PROBE_DOWN = 1, BBR_BW_PROBE_CRUISE = 2, BBR_BW_PROBE_REFILL = 3 };

static const u32 bbr_min_rtt_win_sec = 10, bbr_probe_rtt_mode_ms = 200;
static const int bbr_min_tso_rate = 1200000, bbr_pacing_margin_percent = 1;
static const int bbr_startup_pacing_gain = BBR_UNIT * 277 / 100 + 1;
static const int bbr_startup_cwnd_gain = BBR_UNIT * 2;
static const int bbr_drain_gain = BBR_UNIT * 35 / 100;
static const int bbr_cwnd_gain = BBR_UNIT * 2;
static const int bbr_pacing_gain[] = { BBR_UNIT * 5 / 4, BBR_UNIT * 90 / 100, BBR_UNIT, BBR_UNIT };
static const u32 bbr_cwnd_min_target = 4, bbr_full_bw_thresh = BBR_UNIT * 5 / 4, bbr_full_bw_cnt = 3;
static const int bbr_probe_rtt_cwnd_gain = BBR_UNIT * 1 / 2, bbr_extra_acked_gain = BBR_UNIT;
static const u32 bbr_extra_acked_win_rtts = 5, bbr_ack_epoch_acked_reset_thresh = 1U << 20, bbr_extra_acked_max_us = 100 * 1000;
static const u32 bbr_loss_thresh = BBR_UNIT * 2 / 100, bbr_beta = BBR_UNIT * 30 / 100, bbr_inflight_headroom = BBR_UNIT * 15 / 100;

static bool bbr_full_bw_reached(const struct sock *sk) { return ((const struct bbr *)inet_csk_ca(sk))->full_bw_reached; }
static u32 bbr_max_bw(const struct sock *sk) { const struct bbr *b = inet_csk_ca(sk); return max(b->bw_hi[0], b->bw_hi[1]); }
static u32 bbr_bw(const struct sock *sk) { const struct bbr *b = inet_csk_ca(sk); return min(bbr_max_bw(sk), b->bw_lo); }
static u16 bbr_extra_acked(const struct sock *sk) { const struct bbr *b = inet_csk_ca(sk); return max(b->extra_acked[0], b->extra_acked[1]); }

static u64 bbr_rate_bytes_per_sec(struct sock *sk, u64 rate, int gain)
{
    rate *= tcp_sk(sk)->mss_cache;
    rate *= gain;
    rate >>= BBR_SCALE;
    rate *= USEC_PER_SEC / 100 * (100 - bbr_pacing_margin_percent);
    return rate >> BW_SCALE;
}

static unsigned long bbr_bw_to_pacing_rate(struct sock *sk, u32 bw, int gain)
{
    u64 rate = bbr_rate_bytes_per_sec(sk, bw, gain);
    return min_t(u64, rate, sk->sk_max_pacing_rate);
}

static void bbr_init_pacing_rate_from_rtt(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u64 bw;
    u32 rtt_us = tp->srtt_us ? max(tp->srtt_us >> 3, 1U) : USEC_PER_MSEC;
    if (tp->srtt_us) bbr->has_seen_rtt = 1;
    bw = (u64)tp->snd_cwnd * BW_UNIT;
    do_div(bw, rtt_us);
    sk->sk_pacing_rate = bbr_bw_to_pacing_rate(sk, bw, bbr->pacing_gain);
}

static void bbr_set_pacing_rate(struct sock *sk, u32 bw, int gain)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    unsigned long rate = bbr_bw_to_pacing_rate(sk, bw, gain);
    if (unlikely(!bbr->has_seen_rtt && tp->srtt_us)) bbr_init_pacing_rate_from_rtt(sk);
    if (bbr_full_bw_reached(sk) || rate > sk->sk_pacing_rate) sk->sk_pacing_rate = rate;
}

static u32 bbr_min_tso_segs(struct sock *sk) { return sk->sk_pacing_rate < (bbr_min_tso_rate >> 3) ? 1 : 2; }

static u32 bbr_tso_segs_goal(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    u32 bytes = min_t(unsigned long, sk->sk_pacing_rate >> READ_ONCE(sk->sk_pacing_shift), GSO_MAX_SIZE - 1 - MAX_TCP_HEADER);
    return min(max_t(u32, bytes / tp->mss_cache, bbr_min_tso_segs(sk)), 0x7FU);
}

static void bbr_save_cwnd(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    bbr->prior_cwnd = (bbr->prev_ca_state < TCP_CA_Recovery && bbr->mode != BBR_PROBE_RTT) ? tp->snd_cwnd : max(bbr->prior_cwnd, tp->snd_cwnd);
}

static void bbr_cwnd_event(struct sock *sk, enum tcp_ca_event event)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    if (event == CA_EVENT_TX_START && tp->app_limited) {
        bbr->idle_restart = 1;
        bbr->ack_epoch_mstamp = tp->tcp_mstamp;
        bbr->ack_epoch_acked = 0;
        if (bbr->mode == BBR_PROBE_BW) bbr_set_pacing_rate(sk, bbr_bw(sk), BBR_UNIT);
        else if (bbr->mode == BBR_PROBE_RTT) bbr->probe_rtt_done_stamp = 0;
    } else if (event == CA_EVENT_CWND_RESTART) {
        bbr_save_cwnd(sk);
    }
}

static u32 bbr_bdp(struct sock *sk, u32 bw, int gain)
{
    struct bbr *bbr = inet_csk_ca(sk);
    u64 w;
    if (unlikely(bbr->min_rtt_us == ~0U)) return TCP_INIT_CWND;
    w = (u64)bw * bbr->min_rtt_us;
    return (((w * gain) >> BBR_SCALE) + BW_UNIT - 1) / BW_UNIT;
}

static u32 bbr_quantization_budget(struct sock *sk, u32 cwnd)
{
    struct bbr *bbr = inet_csk_ca(sk);
    cwnd = (cwnd + 3 * bbr_tso_segs_goal(sk) + 1) & ~1U;
    if (bbr->mode == BBR_PROBE_BW && bbr->cycle_idx == BBR_BW_PROBE_UP) cwnd += 2;
    return cwnd;
}

static u32 bbr_inflight(struct sock *sk, u32 bw, int gain) { return bbr_quantization_budget(sk, bbr_bdp(sk, bw, gain)); }

static u32 bbr_packets_in_net_at_edt(struct sock *sk, u32 inflight_now)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u64 now_ns = tp->tcp_clock_cache, edt_ns = max(tp->tcp_wstamp_ns, now_ns);
    u32 interval_delivered = (u64)bbr_bw(sk) * div_u64(edt_ns - now_ns, NSEC_PER_USEC) >> BW_SCALE;
    u32 inflight_at_edt = inflight_now + (bbr->pacing_gain > BBR_UNIT ? bbr_tso_segs_goal(sk) : 0);
    return interval_delivered >= inflight_at_edt ? 0 : inflight_at_edt - interval_delivered;
}

static u32 bbr_ack_aggregation_cwnd(struct sock *sk)
{
    if (!bbr_extra_acked_gain || !bbr_full_bw_reached(sk)) return 0;
    return min_t(u32, (bbr_extra_acked_gain * bbr_extra_acked(sk)) >> BBR_SCALE, ((u64)bbr_bw(sk) * bbr_extra_acked_max_us) / BW_UNIT);
}

static u32 bbr_inflight_with_headroom(const struct sock *sk)
{
    struct bbr *bbr = inet_csk_ca(sk);
    u32 headroom;
    if (bbr->inflight_hi == ~0U) return ~0U;
    headroom = max((bbr->inflight_hi * bbr_inflight_headroom) >> BBR_SCALE, 1U);
    return max_t(s32, bbr->inflight_hi - headroom, bbr_cwnd_min_target);
}

static void bbr_bound_cwnd_for_inflight_model(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u32 cap = ~0U;
    if (bbr->mode == BBR_PROBE_BW && bbr->cycle_idx != BBR_BW_PROBE_CRUISE) cap = bbr->inflight_hi;
    else if (bbr->mode == BBR_PROBE_RTT || (bbr->mode == BBR_PROBE_BW && bbr->cycle_idx == BBR_BW_PROBE_CRUISE)) cap = bbr_inflight_with_headroom(sk);
    tp->snd_cwnd = min(tp->snd_cwnd, max_t(u32, min(cap, bbr->inflight_lo), bbr_cwnd_min_target));
}

static void bbr_set_cwnd(struct sock *sk, const struct rate_sample *rs, u32 acked, u32 bw, int gain)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u32 cwnd = tp->snd_cwnd, target_cwnd;
    if (!acked) goto done;
    if (bbr->packet_conservation) { cwnd = max(cwnd, tcp_packets_in_flight(tp) + acked); goto done; }
    target_cwnd = bbr_quantization_budget(sk, bbr_bdp(sk, bw, gain) + bbr_ack_aggregation_cwnd(sk));
    if (bbr_full_bw_reached(sk)) cwnd = min(cwnd + acked, target_cwnd);
    else if (cwnd < target_cwnd || tp->delivered < TCP_INIT_CWND) cwnd += acked;
    cwnd = max(cwnd, bbr_cwnd_min_target);
done:
    tp->snd_cwnd = cwnd;
    bbr_bound_cwnd_for_inflight_model(sk);
    if (bbr->mode == BBR_PROBE_RTT) tp->snd_cwnd = min(tp->snd_cwnd, bbr_cwnd_min_target);
}
static bool bbr_is_inflight_too_high(const struct sock *sk, const struct rate_sample *rs)
{
    return rs->losses > 0 && rs->prior_in_flight && rs->losses > ((u64)rs->prior_in_flight * bbr_loss_thresh >> BBR_SCALE);
}

static void bbr_handle_inflight_too_high(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    bbr->bw_probe_samples = 0;
    if (!rs->is_app_limited)
        bbr->inflight_hi = max_t(u32, rs->prior_in_flight, (u64)bbr_inflight(sk, bbr_max_bw(sk), BBR_UNIT) * (BBR_UNIT - bbr_beta) >> BBR_SCALE);
    if (bbr->mode == BBR_PROBE_BW && bbr->cycle_idx == BBR_BW_PROBE_UP) {
        bbr->cycle_idx = BBR_BW_PROBE_DOWN;
        bbr->cycle_mstamp = tcp_sk(sk)->delivered_mstamp;
    }
}

static void bbr_update_latest_delivery_signals(struct sock *sk, const struct rate_sample *rs)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u64 bw;
    bbr->loss_in_round |= (rs->losses > 0);
    bbr->ecn_in_round |= (tp->delivered_ce > 0);
    if (rs->interval_us <= 0 || rs->delivered < 0) return;
    bw = (u64)rs->delivered * BW_UNIT;
    do_div(bw, rs->interval_us);
    bbr->bw_latest = max_t(u32, bbr->bw_latest, bw);
    bbr->inflight_latest = max_t(u32, bbr->inflight_latest, rs->delivered);
    if (!rs->is_app_limited || bw >= bbr_max_bw(sk)) {
        if (bbr->bw_probe_samples) bbr->bw_hi[1] = max_t(u32, bbr->bw_hi[1], bw);
        else bbr->bw_hi[0] = max_t(u32, bbr->bw_hi[0], bw);
    }
    if (bbr_is_inflight_too_high(sk, rs)) {
        if (bbr->bw_probe_samples) bbr_handle_inflight_too_high(sk, rs);
    } else if (bbr->bw_probe_samples && (bbr->inflight_hi == ~0U || rs->prior_in_flight > bbr->inflight_hi)) {
        bbr->inflight_hi = rs->prior_in_flight;
    }
    if (rs->prior_delivered >= bbr->next_rtt_delivered) { bbr->next_rtt_delivered = tp->delivered; bbr->round_start = 1; }
    else bbr->round_start = 0;
}

static void bbr_advance_latest_delivery_signals(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr->round_start) { bbr->bw_latest = 0; bbr->inflight_latest = 0; bbr->loss_in_round = 0; bbr->ecn_in_round = 0; }
}

static void bbr_reset_lower_bounds(struct sock *sk) { struct bbr *bbr = inet_csk_ca(sk); bbr->bw_lo = ~0U; bbr->inflight_lo = ~0U; }

static void bbr_adapt_lower_bounds(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr->mode == BBR_PROBE_BW && bbr->cycle_idx == BBR_BW_PROBE_UP) return;
    if (bbr->loss_in_round) {
        if (bbr->bw_lo == ~0U) bbr->bw_lo = max_t(u32, bbr_max_bw(sk), bbr->bw_latest);
        if (bbr->inflight_lo == ~0U) bbr->inflight_lo = tp->snd_cwnd;
        bbr->bw_lo = max_t(u32, bbr->bw_latest, (u64)bbr->bw_lo * (BBR_UNIT - bbr_beta) >> BBR_SCALE);
        bbr->inflight_lo = max_t(u32, bbr->inflight_latest, (u64)bbr->inflight_lo * (BBR_UNIT - bbr_beta) >> BBR_SCALE);
    }
    if (bbr->ecn_in_round && (tp->ecn_flags & TCP_ECN_OK)) {
        if (bbr->inflight_lo == ~0U) bbr->inflight_lo = tp->snd_cwnd;
        bbr->inflight_lo = min_t(u32, bbr->inflight_lo, (u64)bbr->inflight_lo * (BBR_UNIT - (bbr_beta >> 1)) >> BBR_SCALE);
    }
}

static void bbr_update_ack_aggregation(struct sock *sk, const struct rate_sample *rs)
{
    u32 epoch_us, expected_acked, extra_acked;
    struct bbr *bbr = inet_csk_ca(sk);
    struct tcp_sock *tp = tcp_sk(sk);
    if (!bbr_extra_acked_gain || rs->acked_sacked <= 0 || rs->delivered < 0 || rs->interval_us <= 0) return;
    if (bbr->round_start && ++bbr->extra_acked_win_rtts >= bbr_extra_acked_win_rtts) {
        bbr->extra_acked_win_rtts = 0;
        bbr->extra_acked_win_idx = bbr->extra_acked_win_idx ? 0 : 1;
        bbr->extra_acked[bbr->extra_acked_win_idx] = 0;
    }
    epoch_us = tcp_stamp_us_delta(tp->delivered_mstamp, bbr->ack_epoch_mstamp);
    expected_acked = ((u64)bbr_bw(sk) * epoch_us) / BW_UNIT;
    if (bbr->ack_epoch_acked <= expected_acked || bbr->ack_epoch_acked + rs->acked_sacked >= bbr_ack_epoch_acked_reset_thresh) {
        bbr->ack_epoch_acked = 0;
        bbr->ack_epoch_mstamp = tp->delivered_mstamp;
        expected_acked = 0;
    }
    bbr->ack_epoch_acked = min_t(u32, 0xFFFFF, bbr->ack_epoch_acked + rs->acked_sacked);
    extra_acked = min(bbr->ack_epoch_acked - expected_acked, tp->snd_cwnd);
    if (extra_acked > bbr->extra_acked[bbr->extra_acked_win_idx]) bbr->extra_acked[bbr->extra_acked_win_idx] = extra_acked;
}

static void bbr_pick_probe_wait(struct sock *sk)
{
    struct bbr *bbr = inet_csk_ca(sk);
    bbr->bw_probe_up_rounds = prandom_u32_max(2);
    bbr->probe_wait_us = (2 + prandom_u32_max(2)) * USEC_PER_SEC;
}

static void bbr_start_bw_probe_refill(struct sock *sk, u32 n)
{
    struct bbr *bbr = inet_csk_ca(sk);
    bbr_reset_lower_bounds(sk);
    bbr->bw_probe_up_rounds = n;
    bbr->bw_probe_up_acks = 0;
    bbr->ack_phase = BBR_ACKS_REFILLING;
    bbr->next_rtt_delivered = tcp_sk(sk)->delivered;
    bbr->cycle_idx = BBR_BW_PROBE_REFILL;
}

static void bbr_start_bw_probe_up(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    bbr->ack_phase = BBR_ACKS_PROBE_STARTING;
    bbr->next_rtt_delivered = tp->delivered;
    bbr->cycle_mstamp = tp->delivered_mstamp;
    bbr->cycle_idx = BBR_BW_PROBE_UP;
    bbr->bw_probe_samples = 1;
    bbr->bw_hi[1] = 0;
}

static void bbr_start_bw_probe_down(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    bbr_reset_lower_bounds(sk);
    if (bbr->bw_hi[1] > 0) { bbr->bw_hi[0] = max(bbr->bw_hi[0], bbr->bw_hi[1]); bbr->bw_hi[1] = 0; }
    bbr->bw_probe_samples = 0;
    bbr_pick_probe_wait(sk);
    bbr->cycle_mstamp = tp->delivered_mstamp;
    bbr->ack_phase = BBR_ACKS_PROBE_STOPPING;
    bbr->next_rtt_delivered = tp->delivered;
    bbr->cycle_idx = BBR_BW_PROBE_DOWN;
}
static void bbr_start_bw_probe_cruise(struct sock *sk)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr->inflight_lo != ~0U) bbr->inflight_lo = min(bbr->inflight_lo, bbr->inflight_hi);
    bbr->cycle_idx = BBR_BW_PROBE_CRUISE;
}

static bool bbr_has_elapsed_in_phase(const struct sock *sk, u32 interval_us)
{
    return tcp_stamp_us_delta(tcp_sk(sk)->delivered_mstamp, ((const struct bbr *)inet_csk_ca(sk))->cycle_mstamp) > interval_us;
}

static bool bbr_check_time_to_probe_bw(struct sock *sk)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr_has_elapsed_in_phase(sk, bbr->probe_wait_us) || bbr->bw_probe_up_rounds > 0) {
        bbr_start_bw_probe_refill(sk, bbr->bw_probe_up_rounds > 0 ? bbr->bw_probe_up_rounds - 1 : 0);
        return true;
    }
    return false;
}

static void bbr_probe_inflight_hi_upward(struct sock *sk, const struct rate_sample *rs)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    u32 delta, cnt;
    if (!tp->is_cwnd_limited || tp->snd_cwnd < bbr->inflight_hi) return;
    bbr->bw_probe_up_acks += rs->acked_sacked;
    if (bbr->bw_probe_up_acks >= bbr->bw_probe_up_cnt) {
        delta = bbr->bw_probe_up_acks / bbr->bw_probe_up_cnt;
        bbr->bw_probe_up_acks -= delta * bbr->bw_probe_up_cnt;
        bbr->inflight_hi += delta;
    }
    if (bbr->round_start) {
        cnt = max(tp->snd_cwnd / (1U << bbr->bw_probe_up_rounds), 1U);
        bbr->bw_probe_up_rounds = min_t(u32, bbr->bw_probe_up_rounds + 1, 30);
        bbr->bw_probe_up_cnt = min_t(u32, cnt, 0x1FF);
    }
}

static void bbr_update_cycle_phase(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    bool is_bw_probe_done = false;
    u32 inflight, bw;
    if (!bbr_full_bw_reached(sk)) return;
    if (bbr_is_inflight_too_high(sk, rs)) { bbr_handle_inflight_too_high(sk, rs); return; }
    inflight = bbr_packets_in_net_at_edt(sk, rs->prior_in_flight);
    bw = bbr_max_bw(sk);
    switch (bbr->cycle_idx) {
    case BBR_BW_PROBE_CRUISE: bbr_check_time_to_probe_bw(sk); break;
    case BBR_BW_PROBE_REFILL: if (bbr->round_start) bbr_start_bw_probe_up(sk); break;
    case BBR_BW_PROBE_UP:
        if ((bbr->prev_ca_state < TCP_CA_Recovery && inet_csk(sk)->icsk_ca_state >= TCP_CA_Recovery) ||
            (bbr_has_elapsed_in_phase(sk, bbr->min_rtt_us) && inflight > bbr_inflight(sk, bw, BBR_UNIT * 5 / 4)))
            is_bw_probe_done = true;
        if (is_bw_probe_done) { bbr->backoff_cnt++; bbr_start_bw_probe_down(sk); }
        else bbr_probe_inflight_hi_upward(sk, rs);
        break;
    case BBR_BW_PROBE_DOWN:
        if (bbr_check_time_to_probe_bw(sk)) return;
        if (inflight <= bbr_inflight_with_headroom(sk) && inflight <= bbr_inflight(sk, bw, BBR_UNIT)) bbr_start_bw_probe_cruise(sk);
        break;
    }
}

static void bbr_reset_startup_mode(struct sock *sk) { struct bbr *b = inet_csk_ca(sk); b->mode = BBR_STARTUP; b->pacing_gain = bbr_startup_pacing_gain; b->cwnd_gain = bbr_startup_cwnd_gain; }
static void bbr_reset_probe_bw_mode(struct sock *sk) { struct bbr *b = inet_csk_ca(sk); b->mode = BBR_PROBE_BW; bbr_start_bw_probe_down(sk); }
static void bbr_reset_mode(struct sock *sk) { if (!bbr_full_bw_reached(sk)) bbr_reset_startup_mode(sk); else bbr_reset_probe_bw_mode(sk); }

static void bbr_check_full_bw_reached(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr_full_bw_reached(sk) || !bbr->round_start || rs->is_app_limited) return;
    if (bbr_max_bw(sk) >= ((u64)bbr->full_bw * bbr_full_bw_thresh >> BBR_SCALE)) { bbr->full_bw = bbr_max_bw(sk); bbr->full_bw_cnt = 0; return; }
    if (++bbr->full_bw_cnt >= bbr_full_bw_cnt) { bbr->full_bw_now = 1; bbr->full_bw_reached = 1; }
}

static void bbr_check_drain(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr->mode == BBR_STARTUP && bbr_full_bw_reached(sk)) {
        bbr->mode = BBR_DRAIN; bbr->pacing_gain = bbr_drain_gain; bbr->cwnd_gain = bbr_startup_cwnd_gain;
        tcp_sk(sk)->snd_ssthresh = bbr_inflight(sk, bbr_max_bw(sk), BBR_UNIT);
    }
    if (bbr->mode == BBR_DRAIN && bbr_packets_in_net_at_edt(sk, tcp_packets_in_flight(tcp_sk(sk))) <= bbr_inflight(sk, bbr_max_bw(sk), BBR_UNIT))
        bbr_reset_probe_bw_mode(sk);
}

static void bbr_update_min_rtt(struct sock *sk, const struct rate_sample *rs)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    bool filter_expired = after(tcp_jiffies32, bbr->probe_rtt_min_stamp + bbr_min_rtt_win_sec * HZ);
    if (rs->rtt_us >= 0 && (rs->rtt_us < bbr->probe_rtt_min_us || (filter_expired && !rs->is_ack_delayed))) {
        bbr->probe_rtt_min_us = rs->rtt_us; bbr->probe_rtt_min_stamp = tcp_jiffies32;
    }
    if (rs->rtt_us >= 0 && (rs->rtt_us < bbr->min_rtt_us || filter_expired)) {
        bbr->min_rtt_us = rs->rtt_us; bbr->min_rtt_stamp = tcp_jiffies32;
    }
    if (bbr_probe_rtt_mode_ms > 0 && filter_expired && !bbr->idle_restart && bbr->mode != BBR_PROBE_RTT) {
        bbr->mode = BBR_PROBE_RTT; bbr->pacing_gain = BBR_UNIT; bbr->cwnd_gain = bbr_probe_rtt_cwnd_gain;
        bbr_save_cwnd(sk); bbr->probe_rtt_done_stamp = 0;
    }
    if (bbr->mode == BBR_PROBE_RTT) {
        tp->app_limited = (tp->delivered + tcp_packets_in_flight(tp)) ? : 1;
        if (!bbr->probe_rtt_done_stamp && tcp_packets_in_flight(tp) <= bbr_cwnd_min_target) {
            bbr->probe_rtt_done_stamp = tcp_jiffies32 + msecs_to_jiffies(bbr_probe_rtt_mode_ms);
            bbr->probe_rtt_round_done = 0; bbr->next_rtt_delivered = tp->delivered;
        } else if (bbr->probe_rtt_done_stamp) {
            if (bbr->round_start) bbr->probe_rtt_round_done = 1;
            if (bbr->probe_rtt_round_done && after(tcp_jiffies32, bbr->probe_rtt_done_stamp)) {
                bbr->probe_rtt_min_stamp = tcp_jiffies32;
                tp->snd_cwnd = max(tp->snd_cwnd, bbr->prior_cwnd);
                bbr_reset_mode(sk);
            }
        }
    }
    if (rs->delivered > 0) bbr->idle_restart = 0;
}

static void bbr_update_gains(struct sock *sk)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (bbr->mode == BBR_STARTUP) { bbr->pacing_gain = bbr_startup_pacing_gain; bbr->cwnd_gain = bbr_startup_cwnd_gain; }
    else if (bbr->mode == BBR_DRAIN) { bbr->pacing_gain = bbr_drain_gain; bbr->cwnd_gain = bbr_startup_cwnd_gain; }
    else if (bbr->mode == BBR_PROBE_BW) { bbr->pacing_gain = bbr->idle_restart ? BBR_UNIT : bbr_pacing_gain[bbr->cycle_idx]; bbr->cwnd_gain = bbr_cwnd_gain; }
    else if (bbr->mode == BBR_PROBE_RTT) { bbr->pacing_gain = BBR_UNIT; bbr->cwnd_gain = bbr_probe_rtt_cwnd_gain; }
}

static void bbr_main(struct sock *sk, const struct rate_sample *rs)
{
    struct bbr *bbr = inet_csk_ca(sk);
    u32 bw;
    bbr_update_latest_delivery_signals(sk, rs);
    bbr_update_ack_aggregation(sk, rs);
    bbr_update_cycle_phase(sk, rs);
    bbr_check_full_bw_reached(sk, rs);
    bbr_check_drain(sk, rs);
    bbr_update_min_rtt(sk, rs);
    bbr_adapt_lower_bounds(sk);
    bbr_advance_latest_delivery_signals(sk, rs);
    bbr_update_gains(sk);
    bw = bbr_bw(sk);
    bbr_set_pacing_rate(sk, bw, bbr->pacing_gain);
    bbr_set_cwnd(sk, rs, rs->acked_sacked, bw, bbr->cwnd_gain);
}

static void bbr_init(struct sock *sk)
{
    struct tcp_sock *tp = tcp_sk(sk);
    struct bbr *bbr = inet_csk_ca(sk);
    BUILD_BUG_ON(sizeof(struct bbr) > ICSK_CA_PRIV_SIZE);
    memset(bbr, 0, sizeof(struct bbr));
    tp->snd_ssthresh = TCP_INFINITE_SSTHRESH;
    bbr->min_rtt_us = tp->srtt_us ? : ~0U;
    bbr->min_rtt_stamp = tcp_jiffies32;
    bbr->probe_rtt_min_us = tp->srtt_us ? : ~0U;
    bbr->probe_rtt_min_stamp = tcp_jiffies32;
    bbr->prev_ca_state = TCP_CA_Open;
    bbr->next_rtt_delivered = tp->delivered;
    bbr->bw_lo = ~0U;
    bbr->inflight_lo = ~0U;
    bbr->inflight_hi = ~0U;
    bbr->bw_probe_up_cnt = 0x1FF;
    bbr->ack_epoch_mstamp = tp->tcp_mstamp;
    bbr_reset_startup_mode(sk);
    bbr_init_pacing_rate_from_rtt(sk);
    cmpxchg(&sk->sk_pacing_status, SK_PACING_NONE, SK_PACING_NEEDED);
}

static u32 bbr_sndbuf_expand(struct sock *sk) { return 3; }
static u32 bbr_undo_cwnd(struct sock *sk) { struct bbr *b = inet_csk_ca(sk); b->full_bw = 0; b->full_bw_cnt = 0; b->loss_in_round = 0; return tcp_sk(sk)->snd_cwnd; }
static u32 bbr_ssthresh(struct sock *sk) { bbr_save_cwnd(sk); return tcp_sk(sk)->snd_ssthresh; }
static size_t bbr_get_info(struct sock *sk, u32 ext, int *attr, union tcp_cc_info *info)
{
    if (ext & (1 << (INET_DIAG_BBRINFO - 1)) || ext & (1 << (INET_DIAG_VEGASINFO - 1))) {
        struct tcp_sock *tp = tcp_sk(sk);
        struct bbr *bbr = inet_csk_ca(sk);
        u64 bw = (u64)bbr_bw(sk) * tp->mss_cache * USEC_PER_SEC >> BW_SCALE;
        memset(&info->bbr, 0, sizeof(info->bbr));
        info->bbr.bbr_bw_lo = (u32)bw;
        info->bbr.bbr_bw_hi = (u32)(bw >> 32);
        info->bbr.bbr_min_rtt = bbr->min_rtt_us;
        info->bbr.bbr_pacing_gain = bbr->pacing_gain;
        info->bbr.bbr_cwnd_gain = bbr->cwnd_gain;
        *attr = INET_DIAG_BBRINFO;
        return sizeof(info->bbr);
    }
    return 0;
}

static void bbr_set_state(struct sock *sk, u8 new_state)
{
    struct bbr *bbr = inet_csk_ca(sk);
    if (new_state == TCP_CA_Loss) {
        struct rate_sample rs = { .losses = 1 };
        bbr->prev_ca_state = TCP_CA_Loss; bbr->full_bw = 0; bbr->round_start = 1;
        bbr_update_latest_delivery_signals(sk, &rs);
        bbr_adapt_lower_bounds(sk);
    } else {
        if (bbr->prev_ca_state == TCP_CA_Loss && new_state != TCP_CA_Loss) bbr_reset_lower_bounds(sk);
        bbr->prev_ca_state = new_state;
    }
}

static struct tcp_congestion_ops tcp_bbr_cong_ops __read_mostly = {
    .flags = TCP_CONG_NON_RESTRICTED, .name = "bbr", .owner = THIS_MODULE,
    .init = bbr_init, .cong_control = bbr_main, .sndbuf_expand = bbr_sndbuf_expand,
    .undo_cwnd = bbr_undo_cwnd, .cwnd_event = bbr_cwnd_event, .ssthresh = bbr_ssthresh,
    .min_tso_segs = bbr_min_tso_segs, .get_info = bbr_get_info, .set_state = bbr_set_state,
};

static int __init bbr_register(void) { BUILD_BUG_ON(sizeof(struct bbr) > ICSK_CA_PRIV_SIZE); return tcp_register_congestion_control(&tcp_bbr_cong_ops); }
static void __exit bbr_unregister(void) { tcp_unregister_congestion_control(&tcp_bbr_cong_ops); }
module_init(bbr_register);
module_exit(bbr_unregister);
MODULE_LICENSE("Dual BSD/GPL");
MODULE_DESCRIPTION("TCP BBRv3");
