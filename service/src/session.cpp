// SPDX-License-Identifier: MIT
#include "session.h"

#include <bluetoothapis.h>
#include <cfgmgr32.h>

#include <algorithm>
#include <cstring>

#include "log.h"
#include "oa2dp/encoder.h"
#include "oa2dp/media.h"
#include "oa2dp/pcm_ring.h"

namespace oa2dp {
namespace {

constexpr DWORD kPeerConfigGraceMs = 1500;  // let the headset configure us first
constexpr DWORD kIdleSuspendMs = 3000;      // SUSPEND after this much silence
constexpr DWORD kReconnectPollMs = 5000;
constexpr DWORD kAclStatePollMs = 1000;
constexpr uint32_t kAbrHighWater = 6;       // queued media packets
constexpr uint32_t kAbrLowWater = 2;
constexpr uint32_t kAbrDownHoldMs = 300;
constexpr uint32_t kAbrUpHoldMs = 5000;

bool fixed_sbc(const oa2dp_codec_caps &c)
{
    return c.codec == OA2DP_CODEC_SBC && oa2dp_codec_sample_rate(&c) == OA2DP_MVP_RATE &&
           oa2dp_codec_channels(&c) == OA2DP_MVP_CHANNELS;
}

void fixed_local_caps(oa2dp_codec_caps &c)
{
    oa2dp_codec_local_caps(OA2DP_CODEC_SBC, &c);
    c.u.sbc.freq = OA2DP_MVP_RATE == 48000u ? OA2DP_SBC_FREQ_48000 : OA2DP_SBC_FREQ_44100;
    c.u.sbc.chmode &= (uint8_t)~OA2DP_SBC_CH_MONO;
}

bool is_after(DWORD now, DWORD deadline) { return static_cast<LONG>(now - deadline) >= 0; }

oa2dp_avdtp_caps make_config_caps(const oa2dp_codec_caps &cfg, bool delay_reporting)
{
    oa2dp_avdtp_caps c{};
    uint8_t ie[OA2DP_CODEC_IE_MAX];
    int n = oa2dp_codec_build(&cfg, ie, sizeof(ie));
    c.media_transport = true;
    c.delay_reporting = delay_reporting;
    if (n > 0) {
        c.media_codec = true;
        c.codec_len = static_cast<uint8_t>(n);
        std::memcpy(c.codec, ie, static_cast<size_t>(n));
    }
    return c;
}

std::string codec_label(const oa2dp_codec_caps &c) { return oa2dp_codec_name(c.codec); }

/* Decode the public WDK reason while preserving its raw number in the log.
 * HCI disconnect reports a stack/controller event; it does not identify who initiated it. */
const char *l2cap_disconnect_reason_label(ULONG reason)
{
    switch (reason) {
    case Oa2dpDisconnectHci: return "HCI-disconnect";
    case Oa2dpDisconnectRemoteL2capRequest: return "remote-L2CAP-request";
    case Oa2dpDisconnectRadioPoweredDown: return "radio-powered-down";
    case Oa2dpDisconnectHardwareRemoval: return "hardware-removal";
    default: return "unknown";
    }
}

}  // namespace

Session::Session(std::wstring transport_path) : path_(std::move(transport_path))
{
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

Session::~Session()
{
    stop();
    if (audio_notify_) {
        CM_Unregister_Notification(audio_notify_);
        audio_notify_ = nullptr;
    }
    if (transport_notify_) {
        CM_Unregister_Notification(transport_notify_);
        transport_notify_ = nullptr;
    }
    if (stop_event_)
        CloseHandle(stop_event_);
}

bool Session::register_device_notification(HANDLE target, HCMNOTIFICATION &notification)
{
    if (notification)
        return true;
    CM_NOTIFY_FILTER filter{};
    filter.cbSize = sizeof(filter);
    filter.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEHANDLE;
    filter.u.DeviceHandle.hTarget = target;
    CONFIGRET cr = CM_Register_Notification(&filter, this, &Session::device_notify,
                                            &notification);
    if (cr != CR_SUCCESS)
        LOGE("device-handle notification registration failed: 0x%lX", cr);
    return cr == CR_SUCCESS;
}

void Session::start()
{
    std::lock_guard<std::mutex> lock(lifecycle_mu_);
    if (worker_active_ && !stopping_)
        return;
    if (main_.joinable())
        main_.join();
    reset_runtime_state();
    worker_active_ = true;
    main_ = std::thread([this] {
        main_loop();
        worker_active_ = false;
    });
}

void Session::stop()
{
    std::lock_guard<std::mutex> lock(lifecycle_mu_);
    stopping_ = true;
    SetEvent(stop_event_);
    cv_.notify_all();
    // Cancel outstanding synchronous-with-timeout IOCTLs from the callback
    // thread. The session owner still performs every handle close after it
    // has joined the I/O workers.
    tr_.cancel_all();
    audio_.cancel_all();
    if (main_.joinable())
        main_.join();
    worker_active_ = false;
    // Windows removes the transport interface when a user deletes/unpairs a device.
    // Clear per-address intent only when the Bluetooth API positively confirms the
    // address is no longer remembered; ordinary case/link disconnects retain it.
    if (info_.RemoteAddress != 0) {
        BLUETOOTH_DEVICE_INFO bdi{};
        bdi.dwSize = sizeof(bdi);
        bdi.Address.ullLong = info_.RemoteAddress;
        if (BluetoothGetDeviceInfo(nullptr, &bdi) == ERROR_SUCCESS && !bdi.fRemembered) {
            if (save_connect_preference(info_.RemoteAddress,
                                        ProfileConnectPreference::Unspecified)) {
                connect_intent_.reset();
                persisted_connect_preference_ = ProfileConnectPreference::Unspecified;
                LOGI("connection preference cleared after confirmed unpair");
            } else {
                LOGW("could not clear connection preference after confirmed unpair");
            }
        }
    }
}

void Session::reset_runtime_state()
{
    ResetEvent(stop_event_);
    stopping_ = false;
    pnp_quiescing_ = false;
    streaming_ = false;
    rx_active_ = false;
    audio_ready_ = false;
    control_ready_ = false;
    next_control_open_ = 0;
    // Reset deferred work when the session object is reused.
    // A previous endpoint must not publish into the next session.
    jack_retries_ = 0;
    jack_due_ = 0;
    info_ = {};
    settings_ = {};
    name_.clear();
    av_ = {};
    sep_codec_.clear();
    responses_.clear();
    sig_mtu_ = media_mtu_ = 0;
    sig_open_ = media_open_ = false;
    local_seid_ = 0;
    config_ = {};
    remote_caps_ = {};
    have_remote_caps_ = false;
    audio_running_ = false;
    idle_since_ = init_deadline_ = next_reconnect_ = next_acl_check_ = 0;
    next_acl_query_warning_ = 0;
    playback_retry_.reset();
    acl_disconnect_monitor_.reset();
    need_remote_caps_ = false;
    connect_intent_.reset();
    persisted_connect_preference_ = ProfileConnectPreference::Unspecified;
    delay_report_us_ = 0;
    {
        std::lock_guard<std::mutex> lock(mu_);
        rx_q_.clear();
        cmd_q_.clear();
    }
    {
        std::lock_guard<std::mutex> lock(status_mu_);
        status_ = {};
    }
}

void Session::persist_connect_preference()
{
    const auto preference = connect_intent_.preference();
    if (preference == persisted_connect_preference_)
        return;
    if (save_connect_preference(info_.RemoteAddress, preference)) {
        persisted_connect_preference_ = preference;
        LOGI("connection preference saved: %u", static_cast<unsigned>(preference));
    } else {
        LOGW("could not persist connection preference");
    }
}

void Session::observe_acl_connected()
{
    connect_intent_.observe_acl_connected();
    persist_connect_preference();
}

void Session::observe_peer_signaling()
{
    connect_intent_.observe_peer_signaling();
    persist_connect_preference();
}

void Session::observe_audio_demand()
{
    connect_intent_.observe_audio_demand();
    persist_connect_preference();
}

DWORD CALLBACK Session::device_notify(HCMNOTIFICATION, PVOID context,
                                      CM_NOTIFY_ACTION action,
                                      PCM_NOTIFY_EVENT_DATA, DWORD)
{
    auto *self = static_cast<Session *>(context);
    switch (action) {
    case CM_NOTIFY_ACTION_DEVICEQUERYREMOVE:
        LOGI("PnP query-remove: draining session %ls", self->path_.c_str());
        self->pnp_quiescing_ = true;
        self->stop();  // joins the owner thread after all device handles are closed
        return ERROR_SUCCESS;
    case CM_NOTIFY_ACTION_DEVICEQUERYREMOVEFAILED:
        LOGI("PnP query-remove cancelled: reopening session %ls", self->path_.c_str());
        self->start();
        return ERROR_SUCCESS;
    case CM_NOTIFY_ACTION_DEVICEREMOVEPENDING:
    case CM_NOTIFY_ACTION_DEVICEREMOVECOMPLETE:
        LOGI("PnP device removal: stopping session %ls", self->path_.c_str());
        self->pnp_quiescing_ = true;
        self->stop();
        return ERROR_SUCCESS;
    default:
        return ERROR_SUCCESS;
    }
}

void Session::post(const Command &c)
{
    {
        std::lock_guard<std::mutex> lock(mu_);
        cmd_q_.push_back(c);
    }
    cv_.notify_all();
}

// ---------------------------------------------------------------------------
// Helper threads
// ---------------------------------------------------------------------------

void Session::rx_loop()
{
    std::vector<uint8_t> buf(OA2DP_AVDTP_MSG_MAX + 3);
    while (!stopping_) {
        if (!rx_active_) {
            WaitForSingleObject(stop_event_, 50);
            continue;
        }
        int n = tr_.recv(Oa2dpChannelSignaling, buf.data(), buf.size(), 500, stop_event_);
        if (n > 0) {
            std::lock_guard<std::mutex> lock(mu_);
            rx_q_.emplace_back(buf.begin(), buf.begin() + n);
            cv_.notify_all();
        } else if (n < 0 && rx_active_.exchange(false) && !stopping_) {
            // Keep receive-path closure separate from the driver channel-closed event.
            // Their order against START shows whether an AVDTP response could still arrive.
            post({Cmd::SignalingClosedByReceiveError});
        }
    }
}

void Session::event_loop()
{
    while (!stopping_) {
        OA2DP_EVENT ev{};
        if (!tr_.wait_event(ev, stop_event_)) {
            WaitForSingleObject(stop_event_, 100);
            continue;
        }
        Command c{};
        c.channel = ev.Channel;
        c.disconnectReason = ev.DisconnectReason;
        switch (ev.Type) {
        case Oa2dpEventChannelOpened:
            c.cmd = ev.Kind == Oa2dpChannelMedia ? Cmd::MediaOpenedByPeer
                                                 : Cmd::SignalingOpenedByPeer;
            break;
        case Oa2dpEventChannelClosed:
            // Preserve the kernel event source separately from a receive-side failure.
            c.cmd = ev.Kind == Oa2dpChannelMedia ? Cmd::MediaClosed : Cmd::SignalingClosedByDriverEvent;
            break;
        case Oa2dpEventDeviceGone:
            c.cmd = Cmd::DeviceGone;
            break;
        default:
            continue;
        }
        post(c);
    }
}

void Session::audio_loop()
{
    while (!stopping_) {
        if (!audio_ready_) {
            WaitForSingleObject(stop_event_, 100);
            continue;
        }
        Command c{};
        c.cmd = Cmd::AudioFormat;
        if (audio_.wait_format(c.format, stop_event_))
            post(c);
        else
            WaitForSingleObject(stop_event_, 100);
    }
}

// ---------------------------------------------------------------------------
// AVDTP plumbing (main thread)
// ---------------------------------------------------------------------------

int Session::cb_send(void *user, const uint8_t *pdu, size_t len)
{
    auto *s = static_cast<Session *>(user);
    return s->tr_.send(Oa2dpChannelSignaling, pdu, len) ? 0 : -1;
}

uint32_t Session::cb_now(void *) { return GetTickCount(); }

void Session::cb_event(void *user, const oa2dp_avdtp_event *ev)
{
    static_cast<Session *>(user)->on_avdtp_event(*ev);
}

uint8_t Session::cb_check(void *user, uint8_t seid, const oa2dp_avdtp_caps *cfg, uint8_t *cat)
{
    auto *s = static_cast<Session *>(user);
    *cat = OA2DP_AVDTP_CAT_MEDIA_CODEC;
    auto it = s->sep_codec_.find(seid);
    oa2dp_codec_caps want{}, local{};
    if (it == s->sep_codec_.end() || oa2dp_codec_parse(cfg->codec, cfg->codec_len, &want) != OA2DP_OK)
        return OA2DP_A2DP_NOT_SUPPORTED_CODEC_TYPE;
    fixed_local_caps(local);
    return oa2dp_codec_check_config(&local, &want);
}

bool Session::pump(DWORD timeout_ms)
{
    std::vector<uint8_t> pdu;
    {
        std::unique_lock<std::mutex> lock(mu_);
        if (!cv_.wait_for(lock, std::chrono::milliseconds(timeout_ms),
                          [this] { return !rx_q_.empty() || stopping_; }))
            return false;
        if (stopping_ || rx_q_.empty())
            return false;
        pdu = std::move(rx_q_.front());
        rx_q_.pop_front();
    }
    oa2dp_avdtp_input(&av_, pdu.data(), pdu.size());
    return true;
}

bool Session::request(int label, oa2dp_avdtp_event &out, DWORD timeout_ms)
{
    if (label < 0)
        return false;
    // Only main_loop pumps received responses, and this call is not nested.
    // Discard a cached response belonging to an earlier use of this label.
    responses_.erase(label);
    DWORD deadline = GetTickCount() + timeout_ms;
    while (!stopping_ && sig_open_) {
        auto it = responses_.find(label);
        if (it != responses_.end()) {
            out = it->second;
            responses_.erase(it);
            return !out.timed_out && out.msg_type == OA2DP_AVDTP_MSG_ACCEPT;
        }
        if (is_after(GetTickCount(), deadline)) {
            oa2dp_avdtp_check_timeouts(&av_);
            out = {};
            out.timed_out = true;
            return false;
        }
        pump(50);
    }
    return false;
}

void Session::on_avdtp_event(const oa2dp_avdtp_event &ev)
{
    if (ev.timed_out || ev.msg_type != OA2DP_AVDTP_MSG_COMMAND) {
        responses_[ev.label] = ev;
        return;
    }
    // Commands the headset sent and the core already accepted.
    switch (ev.signal_id) {
    case OA2DP_AVDTP_SET_CONFIGURATION:
        if (oa2dp_codec_parse(ev.caps.codec, ev.caps.codec_len, &config_) == OA2DP_OK) {
            local_seid_ = ev.local_seid;
            have_remote_caps_ = false;
            need_remote_caps_ = true;
            init_deadline_ = 0;
            LOGI("headset configured %s at %u Hz", oa2dp_codec_name(config_.codec),
                 oa2dp_codec_sample_rate(&config_));
            publish("configured");
        }
        break;
    case OA2DP_AVDTP_RECONFIGURE:
        if (ev.caps.media_codec)
            oa2dp_codec_parse(ev.caps.codec, ev.caps.codec_len, &config_);
        break;
    case OA2DP_AVDTP_START:
        begin_streaming();
        break;
    case OA2DP_AVDTP_SUSPEND:
    case OA2DP_AVDTP_CLOSE:
    case OA2DP_AVDTP_ABORT:
        end_streaming();
        break;
    case OA2DP_AVDTP_DELAYREPORT:
        delay_report_us_ = static_cast<uint32_t>(ev.delay) * 100;
        if (audio_ready_)
            audio_.set_latency(0, delay_report_us_);
        LOGI("headset delay report: %u us", delay_report_us_.load());
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------------------
// Procedures (main thread)
// ---------------------------------------------------------------------------

bool Session::connect_signaling()
{
    OA2DP_CHANNEL_INFO ci{};
    if (!tr_.open_channel(Oa2dpChannelSignaling, ci))
        return false;
    sig_mtu_ = ci.OutMtu;
    av_.out_mtu = sig_mtu_ < 48 ? 48 : sig_mtu_;
    sig_open_ = true;
    rx_active_ = true;
    LOGI("signalling channel open (MTU %u)", sig_mtu_);
    if (control_ready_) {
        publish_jack();
    }
    return true;
}

bool Session::open_media_channel()
{
    if (media_open_)
        return true;
    OA2DP_CHANNEL_INFO ci{};
    if (!tr_.open_channel(Oa2dpChannelMedia, ci))
        return false;
    media_mtu_ = ci.OutMtu;
    media_open_ = true;
    LOGI("media channel open (MTU %u)", media_mtu_);
    return true;
}

bool Session::configure_as_initiator()
{
    oa2dp_avdtp_event ev{};
    if (!request(oa2dp_avdtp_discover(&av_), ev)) {
        LOGW("DISCOVER failed");
        return false;
    }

    struct Candidate {
        uint8_t seid;
        oa2dp_codec_caps caps;
        bool delay_reporting;
    };
    std::vector<Candidate> found;
    for (uint8_t i = 0; i < ev.sep_count; i++) {
        const auto &sep = ev.seps[i];
        if (sep.in_use || sep.tsep != OA2DP_AVDTP_TSEP_SNK || sep.media_type != OA2DP_MEDIA_TYPE_AUDIO)
            continue;
        oa2dp_avdtp_event caps{};
        bool ok = request(oa2dp_avdtp_get_capabilities(&av_, sep.seid, true), caps);
        if (!ok && caps.msg_type == OA2DP_AVDTP_MSG_GENERAL_REJECT)  // AVDTP 1.0 peer
            ok = request(oa2dp_avdtp_get_capabilities(&av_, sep.seid, false), caps);
        Candidate c{};
        c.seid = sep.seid;
        c.delay_reporting = caps.caps.delay_reporting;
        if (ok && caps.caps.media_codec &&
            oa2dp_codec_parse(caps.caps.codec, caps.caps.codec_len, &c.caps) == OA2DP_OK) {
            LOGI("headset SEP %u: %s", sep.seid, oa2dp_codec_name(c.caps.codec));
            found.push_back(c);
        }
    }

    // Try codecs in the user's priority order; fall back on rejection.
    for (uint8_t p = 0; p < settings_.priority_count; p++) {
        oa2dp_codec_id want = settings_.priority[p];
        if (!oa2dp_encoder_available(want))
            continue;
        uint8_t local = 0;
        for (const auto &kv : sep_codec_)
            if (kv.second == want)
                local = kv.first;
        for (const auto &c : found) {
            if (c.caps.codec != want || !local)
                continue;
            oa2dp_codec_caps cfg{};
            oa2dp_codec_caps local_caps{};
            fixed_local_caps(local_caps);
            if (oa2dp_codec_select(&local_caps, &c.caps, &settings_, &cfg) != OA2DP_OK ||
                !fixed_sbc(cfg)) continue;
            oa2dp_avdtp_caps avc = make_config_caps(cfg, c.delay_reporting);
            oa2dp_avdtp_event r{};
            if (!request(oa2dp_avdtp_set_configuration(&av_, local, c.seid, &avc), r)) {
                LOGW("%s rejected by headset (error 0x%02X)", oa2dp_codec_name(want), r.error_code);
                continue;
            }
            local_seid_ = local;
            config_ = cfg;
            remote_caps_ = c.caps;
            have_remote_caps_ = true;
            LOGI("configured %s, %u Hz, %u ch", oa2dp_codec_name(want),
                 oa2dp_codec_sample_rate(&cfg), oa2dp_codec_channels(&cfg));
            if (!request(oa2dp_avdtp_open(&av_, local), r)) {
                LOGW("OPEN failed");
                request(oa2dp_avdtp_abort(&av_, local), r);
                return false;
            }
            publish("configured");
            return open_media_channel() && setup_audio_endpoint();
        }
    }
    LOGE("no common codec with the headset");
    return false;
}

// The topology miniport can be temporarily absent during endpoint rebuild.
// Re-evaluate the live signalling state on each attempt without sleeping here.
void Session::publish_jack(bool retry)
{
    if (!retry)
        jack_retries_ = 12;
    const DWORD rc = audio_.set_connected(sig_open_);
    if (rc == ERROR_NOT_READY && jack_retries_) {
        // Limit retries to transient readiness errors. Keeping this asynchronous
        // allows disconnect and PnP teardown to supersede an earlier open.
        --jack_retries_;
        jack_due_ = GetTickCount() + 250;
        if (!retry)
            LOGW("jack not ready, deferring publication desired=%u", sig_open_ ? 1u : 0u);
        if (jack_retries_)
            return;
    }
    // Success and permanent errors both terminate the current retry series.
    // Record the final state so the guest trace can distinguish recovery.
    jack_retries_ = 0;
    LOGI("jack publication status=0x%08lx desired=%u retry=%u", rc, sig_open_ ? 1u : 0u, retry ? 1u : 0u);
}

bool Session::setup_audio_endpoint()
{
    if (!fixed_sbc(config_)) return false;
    if (!audio_ready_) {
        if (!control_ready_ && !open_audio_control()) {
            LOGE("audio endpoint for this headset not found (is oa2dpaudio.sys installed?)");
            return false;
        }
        if (!name_.empty())
            audio_.set_name(name_);
        OA2DP_FORMAT_LIST list{};
        list.Count = 1;
        list.Formats[0].SampleRate = OA2DP_MVP_RATE;
        list.Formats[0].Channels = OA2DP_MVP_CHANNELS;
        list.Formats[0].BitsPerSample = 32;
        if (!audio_.set_formats(list)) {
            LOGE("PCM format request failed during endpoint setup");
            return false;
        }
        DWORD pcm_start_error = ERROR_SUCCESS;
        DWORD pcm_start_bytes = 0;
        OA2DP_PCM_INFO pcm_info{};
        if (!audio_.start_pcm(&pcm_start_error, &pcm_start_bytes, &pcm_info)) {
            LOGE("PCM start failed during endpoint setup: win32=%lu bytes=%lu version=%lu rate=%lu frame_bytes=%lu max_frames=%lu",
                 pcm_start_error, pcm_start_bytes, pcm_info.Version, pcm_info.SampleRate,
                 pcm_info.FrameBytes, pcm_info.MaxFrames);
            return false;
        }
        audio_ready_ = true;
    }

    audio_.set_latency(0, delay_report_us_);
    publish_jack();
    return true;
}

bool Session::open_audio_control()
{
    if (control_ready_)
        return true;
    if (!audio_.open(info_.RemoteAddress))
        return false;
    if (!register_device_notification(audio_.get(), audio_notify_)) {
        audio_.close();
        return false;
    }
    control_ready_ = true;
    LOGI("audio control interface ready for Bluetooth profile actions");
    return true;
}

bool Session::start_stream()
{
    if (stopping_ || connect_intent_.manually_disconnected() || !sig_open_ || !media_open_ || !audio_ready_)
        return false;
    oa2dp_avdtp_sep *sep = oa2dp_avdtp_sep_get(&av_, local_seid_);
    if (!sep)
        return false;
    // A failed or lost idle SUSPEND acknowledgement can leave the protocol
    // SEP STREAMING after the encoder has stopped. One bounded SUSPEND retry
    // is allowed on fresh playback demand; never synthesize OPEN or issue
    // START until the peer's accepted reply has moved the SEP to OPEN.
    oa2dp_avdtp_event r{};
    if (sep->state == OA2DP_SEP_STREAMING) {
        if (streaming_)
            return true;
        if (!request(oa2dp_avdtp_suspend(&av_, local_seid_), r)) {
            LOGW("SUSPEND recovery failed (0x%02X)", r.error_code);
            return false;
        }
        sep = oa2dp_avdtp_sep_get(&av_, local_seid_);
    }
    if (stopping_ || !sig_open_ || !media_open_ || !audio_ready_ ||
        !sep || sep->state != OA2DP_SEP_OPEN)
        return false;
    const int start_label = oa2dp_avdtp_start(&av_, local_seid_);
    if (start_label < 0) {
        // A negative label means the core rejected the local START before a request was sent.
        // Preserve the numeric cause so local SEP/state or transport-send errors are not mislabeled as peer rejects.
        LOGW("START not sent: local AVDTP error %d", start_label);
        return false;
    }
    if (!request(start_label, r)) {
        // AVDTP REJECT, GENERAL_REJECT, timeout, and signalling closure are distinct outcomes.
        // Log the response class and transaction label so a zero error byte cannot hide a lost reply.
        if (r.timed_out)
            LOGW("START timed out: label=%u", r.label);
        else if (r.msg_type == OA2DP_AVDTP_MSG_REJECT)
            LOGW("START peer REJECT: label=%u category=0x%02X error=0x%02X",
                 r.label, r.error_category, r.error_code);
        else if (r.msg_type == OA2DP_AVDTP_MSG_GENERAL_REJECT)
            LOGW("START peer GENERAL_REJECT: label=%u", r.label);
        else if (!sig_open_)
            LOGW("START lost with signalling channel: label=%d", start_label);
        else
            LOGW("START failed without AVDTP response: label=%d msg_type=%u error=0x%02X",
                 start_label, r.msg_type, r.error_code);
        return false;
    }
    if (stopping_ || !sig_open_ || !media_open_ || !audio_ready_)
        return false;
    begin_streaming();
    return streaming_;
}

bool Session::request_stream_resume()
{
    const bool started = start_stream();
    // Retry a rejected or timed-out resume while Windows still supplies PCM demand.
    // A successful START clears the deadline; idle or teardown explicitly resets it.
    playback_retry_.attempted(GetTickCount(), started);
    return started;
}

void Session::suspend_stream()
{
    oa2dp_avdtp_sep *sep = oa2dp_avdtp_sep_get(&av_, local_seid_);
    if (!sep || sep->state != OA2DP_SEP_STREAMING)
        return;
    end_streaming();
    oa2dp_avdtp_event r{};
    if (!request(oa2dp_avdtp_suspend(&av_, local_seid_), r))
        LOGW("SUSPEND failed");
    else
        publish("suspended");
}

void Session::reconfigure_rate(uint32_t rate)
{
    oa2dp_avdtp_sep *sep = oa2dp_avdtp_sep_get(&av_, local_seid_);
    if (!sep || rate == oa2dp_codec_sample_rate(&config_))
        return;
    if (!have_remote_caps_) {
        oa2dp_avdtp_event caps{};
        if (request(oa2dp_avdtp_get_capabilities(&av_, sep->remote_seid, true), caps) &&
            oa2dp_codec_parse(caps.caps.codec, caps.caps.codec_len, &remote_caps_) == OA2DP_OK)
            have_remote_caps_ = true;
        else
            return;
    }
    oa2dp_codec_caps next = config_;
    if (oa2dp_codec_set_rate(&next, &remote_caps_, rate) != OA2DP_OK)
        return;  // Windows resamples; nothing to do

    bool was_streaming = sep->state == OA2DP_SEP_STREAMING;
    if (was_streaming)
        suspend_stream();
    oa2dp_avdtp_caps avc = make_config_caps(next, false);
    oa2dp_avdtp_event r{};
    if (request(oa2dp_avdtp_reconfigure(&av_, local_seid_, &avc), r)) {
        config_ = next;
        LOGI("reconfigured to %u Hz", rate);
        setup_audio_endpoint();
    } else {
        LOGW("RECONFIGURE to %u Hz rejected (0x%02X)", rate, r.error_code);
    }
    if (was_streaming) {
        // Reconfiguration runs from the AudioFormat handler, which owns the single restart attempt.
        // Clear the timer so its request can run now without duplicating START here.
        playback_retry_.reset();
    }
}

void Session::teardown(const char *why)
{
    LOGI("teardown: %s", why);
    end_streaming();
    if (media_open_)
        tr_.close_channel(Oa2dpChannelMedia);
    media_open_ = false;
    rx_active_ = false;
    if (sig_open_)
        tr_.close_channel(Oa2dpChannelSignaling);
    sig_open_ = false;
    if (control_ready_) {
        publish_jack();
    }
    oa2dp_avdtp_reset(&av_);
    responses_.clear();
    local_seid_ = 0;
    init_deadline_ = 0;
    need_remote_caps_ = false;
    have_remote_caps_ = false;
    {
        std::lock_guard<std::mutex> lock(mu_);
        rx_q_.clear();
    }
    next_reconnect_ = GetTickCount() + kReconnectPollMs;
    playback_retry_.reset();
    publish("disconnected");
}

void Session::handle(const Command &c)
{
    switch (c.cmd) {
    case Cmd::SignalingOpenedByPeer:
        if (connect_intent_.manually_disconnected()) {
            LOGI("ignoring stale peer signaling-open during manual disconnect");
            tr_.close_channel(Oa2dpChannelSignaling);
            break;
        }
        sig_mtu_ = c.channel.OutMtu;
        av_.out_mtu = sig_mtu_ < 48 ? 48 : sig_mtu_;
        observe_peer_signaling();
        sig_open_ = true;
        rx_active_ = true;
        if (control_ready_) {
            publish_jack();
        }
        cv_.notify_all();
        init_deadline_ = GetTickCount() + kPeerConfigGraceMs;
        LOGI("headset opened signalling");
        break;
    case Cmd::MediaOpenedByPeer: {
        if (connect_intent_.manually_disconnected()) {
            LOGI("ignoring stale peer media-open during manual disconnect");
            tr_.close_channel(Oa2dpChannelMedia);
            break;
        }
        // Record media-L2CAP arrival separately from Settings/ACL and AVDTP signalling status.
        // A connected card without this event has not established the data-bearing audio channel.
        LOGI("media channel opened by peer (MTU %u)", c.channel.OutMtu);
        media_mtu_ = c.channel.OutMtu;
        media_open_ = true;
        const bool endpoint_ready = setup_audio_endpoint();
        LOGI("media endpoint setup ready=%u", endpoint_ready ? 1u : 0u);
        break;
    }
    // START rejection returns to the caller; a separate event or receive error closes the profile.
    // Log this source before teardown so the runtime trace identifies the actual close path.
    case Cmd::SignalingClosedByDriverEvent:
        LOGW("signalling close source: driver L2CAP callback reason=%lu (%s)",
             c.disconnectReason, l2cap_disconnect_reason_label(c.disconnectReason));
        teardown("signalling closed (driver event)");
        break;
    case Cmd::SignalingClosedByReceiveError:
        LOGW("signalling close source: receive error");
        teardown("signalling closed (receive error)");
        break;
    case Cmd::MediaClosed:
        LOGW("media close source: driver L2CAP callback reason=%lu (%s)",
             c.disconnectReason, l2cap_disconnect_reason_label(c.disconnectReason));
        if (media_open_) {
            media_open_ = false;
            teardown("media closed; renegotiate both channels");
        }
        break;
    case Cmd::DeviceGone:
        stopping_ = true;
        SetEvent(stop_event_);
        break;
    case Cmd::AudioFormat:
        audio_running_ = c.format.Running != 0;
        // PCM running is local Windows render demand, not proof that Bluetooth media is streaming.
        // Log prerequisites before attempting START so missing media/endpoint state is explicit.
        LOGI("PCM format running=%u rate=%lu channels=%u bits=%u signalling=%u media=%u endpoint=%u streaming=%u disconnected=%u",
             audio_running_ ? 1u : 0u, c.format.Format.SampleRate,
             static_cast<unsigned>(c.format.Format.Channels),
             static_cast<unsigned>(c.format.Format.BitsPerSample), sig_open_ ? 1u : 0u, media_open_ ? 1u : 0u,
             audio_ready_ ? 1u : 0u, streaming_ ? 1u : 0u,
             connect_intent_.manually_disconnected() ? 1u : 0u);
        if (audio_running_) {
            // Active playback is a user demand to restore the Bluetooth audio profile.
            // A latched Windows Disconnect still blocks this implicit reconnect request.
            observe_audio_demand();
            idle_since_ = 0;
            if (settings_.follow_source_rate)
                reconfigure_rate(c.format.Format.SampleRate);
            if (!sig_open_)
                next_reconnect_ = GetTickCount();  // user wants sound: connect now
            else if (!streaming_) {
                // Preserve one START attempt; report its result without changing retry timing.
                // This separates local PCM demand from a peer-accepted AVDTP stream start.
                const bool started = request_stream_resume();
                LOGI("PCM-triggered START completed=%u", started ? 1u : 0u);
            }
        } else {
            idle_since_ = GetTickCount();
            playback_retry_.reset();
        }
        break;
    case Cmd::IdleCheck:
        break;
    }
}

void Session::publish(const char *state)
{
    std::lock_guard<std::mutex> lock(status_mu_);
    status_.state = state;
    if (local_seid_) {
        status_.codec = codec_label(config_);
        status_.sample_rate = oa2dp_codec_sample_rate(&config_);
        status_.channels = oa2dp_codec_channels(&config_);
        status_.bits = oa2dp_codec_pcm_bits(&config_, &settings_);
    }
    status_.delay_report_us = delay_report_us_;
    publish_status(info_.RemoteAddress, status_);
}

// ---------------------------------------------------------------------------
// Main loop
// ---------------------------------------------------------------------------

void Session::main_loop()
{
    if (!tr_.open(path_)) {
        LOGE("cannot open %ls (%lu)", path_.c_str(), GetLastError());
        return;
    }
    if (!register_device_notification(tr_.get(), transport_notify_)) {
        tr_.close();
        return;
    }
    if (!tr_.get_info(info_) || info_.Version != OA2DP_IOCTL_VERSION) {
        LOGE("driver version mismatch or GET_INFO failed");
        tr_.close();
        return;
    }
    settings_ = load_settings(info_.RemoteAddress);
    settings_.priority[0] = OA2DP_CODEC_SBC;
    settings_.priority_count = 1;
    settings_.sample_rate = OA2DP_MVP_RATE;
    settings_.follow_source_rate = false;

    BLUETOOTH_DEVICE_INFO bdi{};
    bdi.dwSize = sizeof(bdi);
    bdi.Address.ullLong = info_.RemoteAddress;
    const bool bt_info_available = BluetoothGetDeviceInfo(nullptr, &bdi) == ERROR_SUCCESS;
    if (bt_info_available)
        name_ = bdi.szName;
    // Keep explicit Connect/Disconnect across transport-interface removal and service
    // restarts. A paired-but-never-connected device remains idle as before.
    auto preference = load_connect_preference(info_.RemoteAddress);
    // BluetoothGetDeviceInfo is authoritative only when it succeeds. If the device has
    // been unpaired, discard stale per-address intent so a later fresh pairing starts idle.
    if (bt_info_available && !bdi.fRemembered) {
        preference = ProfileConnectPreference::Unspecified;
        save_connect_preference(info_.RemoteAddress, preference);
    }
    connect_intent_.restore(preference);
    persisted_connect_preference_ = connect_intent_.preference();
    LOGI("session for %ls (%ls)", address_key(info_.RemoteAddress).c_str(), name_.c_str());

    oa2dp_avdtp_callbacks cb{cb_send, cb_now, cb_event, cb_check, nullptr};
    oa2dp_avdtp_init(&av_, &cb, this, 672);
    for (uint8_t i = 0; i < settings_.priority_count; i++) {
        oa2dp_codec_id id = settings_.priority[i];
        if (!oa2dp_encoder_available(id))
            continue;
        oa2dp_codec_caps local{};
        fixed_local_caps(local);
        oa2dp_avdtp_caps caps = make_config_caps(local, true);
        int seid = oa2dp_avdtp_add_sep(&av_, OA2DP_AVDTP_TSEP_SRC, OA2DP_MEDIA_TYPE_AUDIO, &caps);
        if (seid > 0)
            sep_codec_[static_cast<uint8_t>(seid)] = id;
    }
    if (sep_codec_.empty()) {
        LOGE("no encoder available");
        tr_.close();
        return;
    }

    rx_ = std::thread([this] { rx_loop(); });
    ev_ = std::thread([this] { event_loop(); });
    audio_thr_ = std::thread([this] { audio_loop(); });
    publish("connecting");
    next_reconnect_ = GetTickCount();
    next_acl_check_ = GetTickCount();
    DWORD next_bt_diag_poll = 0;
    OA2DP_BT_AUDIO_DIAGNOSTICS last_bt_diag{};
    bool have_bt_diag = false;

    while (!stopping_) {
        DWORD now = GetTickCount();
        OA2DP_BT_AUDIO_ACTION bt_action{};
        if (!control_ready_ && is_after(now, next_control_open_)) {
            next_control_open_ = now + 2000;
            if (open_audio_control())
                next_control_open_ = 0;
        }
        // Drive retries from the existing session loop only while control is live.
        // Never open a radio channel merely to repair a jack notification.
        if (control_ready_ && jack_retries_ && is_after(now, jack_due_))
            publish_jack(true);
        if (control_ready_ && is_after(now, next_bt_diag_poll)) {
            next_bt_diag_poll = now + 1000;
            OA2DP_BT_AUDIO_DIAGNOSTICS d{};
            if (audio_.get_bt_audio_diagnostics(d)) {
                const bool changed = !have_bt_diag ||
                    d.WaveReconnectRequests != last_bt_diag.WaveReconnectRequests ||
                    d.WaveDisconnectRequests != last_bt_diag.WaveDisconnectRequests ||
                    d.TopologyReconnectRequests != last_bt_diag.TopologyReconnectRequests ||
                    d.TopologyDisconnectRequests != last_bt_diag.TopologyDisconnectRequests ||
                    d.WavePropertyRequests != last_bt_diag.WavePropertyRequests ||
                    d.WaveLastPropertyId != last_bt_diag.WaveLastPropertyId ||
                    d.WaveLastVerb != last_bt_diag.WaveLastVerb ||
                    d.WaveLastInstanceSize != last_bt_diag.WaveLastInstanceSize ||
                    d.WaveLastValueSize != last_bt_diag.WaveLastValueSize ||
                    d.WaveLastStatus != last_bt_diag.WaveLastStatus ||
                    d.TopologyPropertyRequests != last_bt_diag.TopologyPropertyRequests ||
                    d.TopologyLastPropertyId != last_bt_diag.TopologyLastPropertyId ||
                    d.TopologyLastVerb != last_bt_diag.TopologyLastVerb ||
                    d.TopologyLastInstanceSize != last_bt_diag.TopologyLastInstanceSize ||
                    d.TopologyLastValueSize != last_bt_diag.TopologyLastValueSize ||
                    d.TopologyLastStatus != last_bt_diag.TopologyLastStatus ||
                    d.QueueAccepted != last_bt_diag.QueueAccepted ||
                    d.QueueRejected != last_bt_diag.QueueRejected ||
                    d.ActionsTaken != last_bt_diag.ActionsTaken ||
                    d.LastQueueStatus != last_bt_diag.LastQueueStatus ||
                    d.LastTakenAction != last_bt_diag.LastTakenAction;
                if (changed) {
                    LOGI("BtAudio property requests: wave(count=%lu id=%lu verb=0x%08lX instance=%lu value=%lu status=0x%08lX) topology(count=%lu id=%lu verb=0x%08lX instance=%lu value=%lu status=0x%08lX)",
                         d.WavePropertyRequests, d.WaveLastPropertyId, d.WaveLastVerb,
                         d.WaveLastInstanceSize, d.WaveLastValueSize, d.WaveLastStatus,
                         d.TopologyPropertyRequests, d.TopologyLastPropertyId, d.TopologyLastVerb,
                         d.TopologyLastInstanceSize, d.TopologyLastValueSize, d.TopologyLastStatus);
                    LOGI("BtAudio route counters: wave(reconnect=%lu disconnect=%lu) topology(reconnect=%lu disconnect=%lu) queue(accepted=%lu rejected=%lu last=0x%08lX) take(polls=%lu actions=%lu last=%lu)",
                         d.WaveReconnectRequests, d.WaveDisconnectRequests,
                         d.TopologyReconnectRequests, d.TopologyDisconnectRequests,
                         d.QueueAccepted, d.QueueRejected, d.LastQueueStatus,
                         d.TakePolls, d.ActionsTaken, d.LastTakenAction);
                }
                last_bt_diag = d;
                have_bt_diag = true;
            } else if (!have_bt_diag) {
                LOGW("BtAudio diagnostics IOCTL unavailable on audio control handle");
                have_bt_diag = true;
            }
        }
        if (control_ready_ && audio_.take_bt_action(bt_action) &&
            bt_action.Type != Oa2dpBtActionNone) {
            BLUETOOTH_DEVICE_INFO before{};
            before.dwSize = sizeof(before);
            before.Address.ullLong = info_.RemoteAddress;
            const bool radio_query_ok = BluetoothGetDeviceInfo(nullptr, &before) == ERROR_SUCCESS;
            const int radio_connected = radio_query_ok ? (before.fConnected ? 1 : 0) : -1;
            LOGI("BtAudio action received: type=%lu radioQuery=%u radioConnected=%d signaling=%u media=%u streaming=%u",
                 bt_action.Type, radio_query_ok ? 1u : 0u, radio_connected,
                 sig_open_ ? 1u : 0u, media_open_ ? 1u : 0u, streaming_ ? 1u : 0u);
            if (bt_action.Type == Oa2dpBtActionDisconnect) {
                connect_intent_.settings_disconnect();
                persist_connect_preference();
                LOGI("Windows KS requested Bluetooth audio disconnect");
                teardown("Windows one-shot disconnect");
            } else if (bt_action.Type == Oa2dpBtActionReconnect) {
                // Keep the explicit Connect intent through transient L2CAP failures and link loss.
                // A later explicit Disconnect clears it before any retry can run.
                connect_intent_.settings_connect();
                persist_connect_preference();
                next_reconnect_ = now;
                LOGI("Windows KS requested Bluetooth audio reconnect");
            }
        }
        if (sig_open_ && is_after(now, next_acl_check_)) {
            next_acl_check_ = now + kAclStatePollMs;
            BLUETOOTH_DEVICE_INFO d{};
            d.dwSize = sizeof(d);
            d.Address.ullLong = info_.RemoteAddress;
            const DWORD acl_query_status = BluetoothGetDeviceInfo(nullptr, &d);
            const bool acl_query_succeeded = acl_query_status == ERROR_SUCCESS;
            if (acl_query_succeeded && d.fConnected) {
                observe_acl_connected();
            } else if (!acl_query_succeeded && is_after(now, next_acl_query_warning_)) {
                next_acl_query_warning_ = now + 10000;
                LOGW("Bluetooth ACL state query unavailable (win32=%lu); treating state as unknown",
                     acl_query_status);
            }
            if (acl_disconnect_monitor_.observe(acl_query_succeeded, d.fConnected)) {
                teardown("Windows reports Bluetooth device disconnected");
                continue;
            }
        }
        // Connect when the headset's ACL link is up (it was switched on) or
        // when Windows starts playing to our endpoint.
        if (!sig_open_ && is_after(GetTickCount(), next_reconnect_)) {
            next_reconnect_ = GetTickCount() + kReconnectPollMs;
            BLUETOOTH_DEVICE_INFO d{};
            d.dwSize = sizeof(d);
            d.Address.ullLong = info_.RemoteAddress;
            bool connected = BluetoothGetDeviceInfo(nullptr, &d) == ERROR_SUCCESS && d.fConnected;
            if (connected)
                observe_acl_connected();
            // Retry only while a profile intent is armed or Windows reports a live ACL.
            // A manual Disconnect disarms intent; a failed Connect keeps its next retry eligible.
            if (connect_intent_.should_attempt(sig_open_, connected)) {
                if (connect_signaling())
                    init_deadline_ = GetTickCount() + kPeerConfigGraceMs;
            }
        }
        if (sig_open_ && init_deadline_ && !local_seid_ && is_after(GetTickCount(), init_deadline_)) {
            init_deadline_ = 0;
            if (!configure_as_initiator())
                teardown("configuration failed");
        }
        if (need_remote_caps_ && local_seid_) {
            need_remote_caps_ = false;
            oa2dp_avdtp_sep *sep = oa2dp_avdtp_sep_get(&av_, local_seid_);
            oa2dp_avdtp_event caps{};
            if (sep && request(oa2dp_avdtp_get_capabilities(&av_, sep->remote_seid, true), caps) &&
                oa2dp_codec_parse(caps.caps.codec, caps.caps.codec_len, &remote_caps_) == OA2DP_OK)
                have_remote_caps_ = true;
            if (media_open_)
                setup_audio_endpoint();
        }
        // Keep recovering a resumed PCM stream when the first AVDTP SUSPEND/START is lost.
        // The retry is local to active playback and stops immediately on idle or manual Disconnect.
        if (audio_running_ && sig_open_ && media_open_ && audio_ready_ && !streaming_ &&
            !connect_intent_.manually_disconnected() && playback_retry_.due(GetTickCount()))
            request_stream_resume();
        if (streaming_ && !audio_running_ && idle_since_ &&
            is_after(GetTickCount(), idle_since_ + kIdleSuspendMs))
            suspend_stream();

        // Process received signalling and queued commands.
        while (pump(0)) {
        }
        std::deque<Command> cmds;
        {
            std::unique_lock<std::mutex> lock(mu_);
            cv_.wait_for(lock, std::chrono::milliseconds(100), [this] {
                return !rx_q_.empty() || !cmd_q_.empty() || stopping_;
            });
            cmds.swap(cmd_q_);
        }
        for (const auto &c : cmds)
            handle(c);
        oa2dp_avdtp_check_timeouts(&av_);
    }

    SetEvent(stop_event_);
    tr_.cancel_all();
    audio_.cancel_all();
    end_streaming();
    if (sig_open_ && !pnp_quiescing_)
        teardown("session stopping");
    for (std::thread *t : {&rx_, &ev_, &audio_thr_})
        if (t->joinable())
            t->join();
    audio_.close();
    control_ready_ = false;
    audio_ready_ = false;
    tr_.close();
    clear_status(info_.RemoteAddress);
    LOGI("session for %ls ended", address_key(info_.RemoteAddress).c_str());
}

// ---------------------------------------------------------------------------
// Streaming
// ---------------------------------------------------------------------------

void Session::begin_streaming()
{
    if (connect_intent_.manually_disconnected() || streaming_ || !media_open_ || !audio_ready_)
        return;
    if (stream_.joinable())  // previous loop exited on its own (encoder error)
        stream_.join();
    streaming_ = true;
    stream_ = std::thread([this] { stream_loop(); });
    publish("streaming");
}

void Session::end_streaming()
{
    const bool was_streaming = streaming_.exchange(false);
    // Even an encoder thread that cleared streaming_ remains joinable.
    if (stream_.joinable())
        stream_.join();
    if (was_streaming)
        publish("open");
}

void Session::stream_loop()
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    const oa2dp_codec_caps cfg = config_;
    const oa2dp_settings set = settings_;
    if (!fixed_sbc(cfg)) {
        LOGE("MVP codec configuration is not supported for the PCM endpoint");
        streaming_ = false;
        post({Cmd::DeviceGone});
        return;
    }
    DWORD pcm_start_error = ERROR_SUCCESS;
    DWORD pcm_start_bytes = 0;
    OA2DP_PCM_INFO pcm_info{};
    if (!audio_.start_pcm(&pcm_start_error, &pcm_start_bytes, &pcm_info)) {
        LOGE("PCM start failed: win32=%lu bytes=%lu version=%lu rate=%lu frame_bytes=%lu max_frames=%lu",
             pcm_start_error, pcm_start_bytes, pcm_info.Version, pcm_info.SampleRate,
             pcm_info.FrameBytes, pcm_info.MaxFrames);
        streaming_ = false;
        post({Cmd::DeviceGone});
        return;
    }

    oa2dp_encoder *enc = nullptr;
    int err = oa2dp_encoder_create(&cfg, &set, media_mtu_, &enc);
    if (err != OA2DP_OK) {
        LOGE("encoder for %s failed: %s", oa2dp_codec_name(cfg.codec), oa2dp_strerror(err));
        streaming_ = false;
        return;
    }
    const oa2dp_encoder_info info = enc->info;
    const uint32_t spc = info.samples_per_call;
    const uint16_t ring_ch = OA2DP_MVP_CHANNELS;
    if (!spc || spc > OA2DP_PCM_MAX_FRAMES) {
        oa2dp_encoder_destroy(enc);
        streaming_ = false;
        return;
    }
    const uint8_t ch = info.channels;

    std::vector<uint8_t> pkt(media_mtu_), out(info.max_output);
    std::vector<float> fbuf(static_cast<size_t>(spc) * ring_ch);
    std::vector<int32_t> pcm(static_cast<size_t>(spc) * std::max<uint16_t>(ring_ch, 2));
    oa2dp_rtp rtp{};
    oa2dp_rtp_init(&rtp, cfg.codec, pkt.data(), pkt.size(), GetTickCount() ^ 0xA2D9u);

    // Codecs whose encoder already sizes frames for the MTU, or that target
    // low latency, send one encoder output per packet.
    const bool flush_each = cfg.codec == OA2DP_CODEC_AAC || cfg.codec == OA2DP_CODEC_LDAC ||
                            cfg.codec == OA2DP_CODEC_APTX_LL;

    oa2dp_abr abr{};
    const bool use_abr = set.adaptive_bitrate && (info.levels > 1 || info.native_abr);
    oa2dp_abr_init(&abr, info.levels, kAbrHighWater, kAbrLowWater, kAbrDownHoldMs, kAbrUpHoldMs);

    uint64_t bytes_submitted = 0;
    uint64_t submission_failures = 0;
    DWORD first_submission_error = ERROR_SUCCESS;
    DWORD window_start = GetTickCount(), last_abr = window_start;
    OA2DP_TX_STATE tx_window_start{};
    bool have_tx_window_start = tr_.tx_state(tx_window_start, 50);
    LOGI("streaming %s: %u Hz, %u ch, %u samples/call", oa2dp_codec_name(cfg.codec),
         info.sample_rate, ch, spc);

    auto send_packet = [&](size_t len) {
        if (!len)
            return;
        DWORD send_error = ERROR_SUCCESS;
        if (tr_.send_media(pkt.data(), len, &send_error)) {
            bytes_submitted += len;
        } else {
            ++submission_failures;
            if (first_submission_error == ERROR_SUCCESS)
                first_submission_error = send_error;
        }
    };

    while (streaming_) {
        DWORD pcm_error = ERROR_SUCCESS;
        int got = audio_.read_pcm(fbuf.data(), spc, stop_event_, &pcm_error);
        if (got < 0) {
            LOGW("PCM read failed; ending session without using stale memory (win32=%lu frames=%u)",
                 pcm_error, spc);
            streaming_ = false;
            post({Cmd::DeviceGone});
            break;
        }
        if (got == 0) { Sleep(2); continue; }
        // Copy -> int32 24-bit -> codec channel layout.
        oa2dp_pcm_float_to_s24(fbuf.data(), pcm.data(), fbuf.size());
        if (ch == 1 && ring_ch == 2) {
            oa2dp_pcm_downmix_to_mono(pcm.data(), pcm.data(), spc);
        } else if (ch == 2 && ring_ch == 1) {
            for (size_t i = spc; i-- > 0;)
                pcm[2 * i] = pcm[2 * i + 1] = pcm[i];
        }

        size_t len = 0;
        uint8_t frames = 0;
        if (oa2dp_encoder_encode(enc, pcm.data(), out.data(), out.size(), &len, &frames) != OA2DP_OK) {
            LOGW("encode failed");
            continue;
        }
        if (len == 0 || frames == 0)
            continue;

        int r = oa2dp_rtp_add_frames(&rtp, out.data(), len, frames, spc);
        if (r == 0) {
            send_packet(oa2dp_rtp_flush(&rtp));
            r = oa2dp_rtp_add_frames(&rtp, out.data(), len, frames, spc);
        }
        if (r == OA2DP_ERR_NOSPC) {  // larger than one packet: fragment
            send_packet(oa2dp_rtp_flush(&rtp));
            size_t off = 0;
            while (off < len) {
                int n = oa2dp_rtp_fragment(&rtp, out.data(), len, spc, &off);
                if (n <= 0)
                    break;
                send_packet(static_cast<size_t>(n));
            }
        } else if (flush_each) {
            send_packet(oa2dp_rtp_flush(&rtp));
        }

        DWORD now = GetTickCount();
        if (use_abr && now - last_abr >= 20) {
            last_abr = now;
            OA2DP_TX_STATE tx{};
            if (tr_.tx_state(tx)) {
                if (info.native_abr && enc->ops->queue_feedback) {
                    enc->ops->queue_feedback(enc, tx.QueuedPackets);
                } else {
                    int level = oa2dp_abr_update(&abr, tx.QueuedPackets, now);
                    if (level >= 0) {
                        oa2dp_encoder_set_level(enc, static_cast<uint8_t>(level));
                        LOGI("link quality: level %d of %u", level, info.levels);
                    }
                }
            }
        }
        if (now - window_start >= 1000) {
            OA2DP_TX_STATE tx_window_end{};
            if (tr_.tx_state(tx_window_end, 50)) {
                if (have_tx_window_start) {
                    LOGI("media TX window: submitted_bytes=%llu submission_failures=%llu first_submit_error=%lu completed_packets=%llu failed_packets=%llu queued_packets=%lu queued_bytes=%lu",
                         static_cast<unsigned long long>(bytes_submitted),
                         static_cast<unsigned long long>(submission_failures),
                         first_submission_error,
                         static_cast<unsigned long long>(tx_window_end.SentPackets - tx_window_start.SentPackets),
                         static_cast<unsigned long long>(tx_window_end.FailedPackets - tx_window_start.FailedPackets),
                         tx_window_end.QueuedPackets, tx_window_end.QueuedBytes);
                } else {
                    LOGI("media TX window: submitted_bytes=%llu submission_failures=%llu first_submit_error=%lu completed_packets=baseline-unavailable failed_packets=baseline-unavailable queued_packets=%lu queued_bytes=%lu",
                         static_cast<unsigned long long>(bytes_submitted),
                         static_cast<unsigned long long>(submission_failures),
                         first_submission_error,
                         tx_window_end.QueuedPackets, tx_window_end.QueuedBytes);
                }
                tx_window_start = tx_window_end;
                have_tx_window_start = true;
            } else {
                LOGW("media TX window: TX-state query failed; submitted_bytes=%llu submission_failures=%llu first_submit_error=%lu",
                     static_cast<unsigned long long>(bytes_submitted),
                     static_cast<unsigned long long>(submission_failures), first_submission_error);
                have_tx_window_start = false;
            }
            std::lock_guard<std::mutex> lock(status_mu_);
            status_.bitrate = static_cast<uint32_t>(bytes_submitted * 8000 / (now - window_start));
            status_.abr_level = abr.level;
            publish_status(info_.RemoteAddress, status_);
            bytes_submitted = 0;
            submission_failures = 0;
            first_submission_error = ERROR_SUCCESS;
            window_start = now;
        }
    }
    send_packet(oa2dp_rtp_flush(&rtp));
    tr_.drain_media();
    oa2dp_encoder_destroy(enc);
}

}  // namespace oa2dp
