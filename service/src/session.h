// SPDX-License-Identifier: MIT
// One Session per headset bound to oa2dp.sys: AVDTP signalling (as INT or
// ACP), codec choice, audio endpoint setup and the encode/send loop.
#pragma once

#include <Windows.h>
#include <cfgmgr32.h>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "driver_io.h"
#include "acl_disconnect_monitor.h"
#include "oa2dp/a2dp_codecs.h"
#include "oa2dp/avdtp.h"
#include "playback_retry.h"
#include "reconnect_policy.h"
#include "settings_store.h"

namespace oa2dp {

class Session {
public:
    explicit Session(std::wstring transport_path);
    ~Session();
    Session(const Session &) = delete;
    Session &operator=(const Session &) = delete;

    void start();
    void stop();
    const std::wstring &path() const { return path_; }

private:
    enum class Cmd {
        SignalingOpenedByPeer,
        SignalingClosedByReceiveError,
        SignalingClosedByDriverEvent,
        MediaOpenedByPeer,
        MediaClosed,
        DeviceGone,
        AudioFormat,
        IdleCheck,
    };
    struct Command {
        Cmd cmd;
        OA2DP_FORMAT_CHANGE format{};
        OA2DP_CHANNEL_INFO channel{};
        // Carry the driver's disconnect reason through the service command queue.
        // Unknown marks events that were not produced by an L2CAP disconnect callback.
        ULONG disconnectReason = static_cast<ULONG>(Oa2dpDisconnectReasonUnknown);
    };

    // threads
    void main_loop();
    void reset_runtime_state();
    bool register_device_notification(HANDLE target, HCMNOTIFICATION &notification);
    static DWORD CALLBACK device_notify(HCMNOTIFICATION notify, PVOID context,
                                        CM_NOTIFY_ACTION action,
                                        PCM_NOTIFY_EVENT_DATA data, DWORD data_size);
    void rx_loop();
    void event_loop();
    void audio_loop();
    void stream_loop();

    // signalling helpers (main thread only)
    void post(const Command &c);
    bool pump(DWORD timeout_ms);  // feed one received SDU, false on timeout
    bool request(int label, oa2dp_avdtp_event &out, DWORD timeout_ms = 4000);
    void handle(const Command &c);
    bool connect_signaling();
    bool configure_as_initiator();
    bool open_media_channel();
    bool open_audio_control();
    bool setup_audio_endpoint();
    bool start_stream();
    bool request_stream_resume();
    void suspend_stream();
    void reconfigure_rate(uint32_t rate);
    void teardown(const char *why);
    void on_avdtp_event(const oa2dp_avdtp_event &ev);
    void begin_streaming();
    void end_streaming();
    void publish(const char *state);
    void persist_connect_preference();
    void observe_acl_connected();
    void observe_peer_signaling();
    void observe_audio_demand();

    // AVDTP callbacks
    static int cb_send(void *user, const uint8_t *pdu, size_t len);
    static uint32_t cb_now(void *user);
    static void cb_event(void *user, const oa2dp_avdtp_event *ev);
    static uint8_t cb_check(void *user, uint8_t seid, const oa2dp_avdtp_caps *cfg, uint8_t *cat);

    std::wstring path_;
    Transport tr_;
    AudioEndpoint audio_;
    OA2DP_DEVICE_INFO info_{};
    oa2dp_settings settings_{};
    std::wstring name_;

    oa2dp_avdtp av_{};
    std::map<uint8_t, oa2dp_codec_id> sep_codec_;  // local SEID -> codec
    std::map<int, oa2dp_avdtp_event> responses_;   // label -> response
    uint16_t sig_mtu_ = 0, media_mtu_ = 0;
    bool sig_open_ = false, media_open_ = false;

    // negotiated stream
    uint8_t local_seid_ = 0;
    oa2dp_codec_caps config_{};
    oa2dp_codec_caps remote_caps_{};  // capabilities of the peer SEP we use
    bool have_remote_caps_ = false;
    bool audio_running_ = false;
    DWORD idle_since_ = 0;
    DWORD init_deadline_ = 0;      // become INT if the peer has not configured us by then
    DWORD next_reconnect_ = 0;
    DWORD next_acl_check_ = 0;
    DWORD next_acl_query_warning_ = 0;
    PlaybackResumeRetry playback_retry_;
    AclDisconnectMonitor acl_disconnect_monitor_{3};
    bool need_remote_caps_ = false;
    // The intent survives remote/link loss, so case-to-ear can recover without another click.
    // Windows Disconnect is authoritative and disarms it until a later explicit Connect.
    ProfileConnectIntent connect_intent_;
    ProfileConnectPreference persisted_connect_preference_ = ProfileConnectPreference::Unspecified;
    bool control_ready_ = false;
    DWORD next_control_open_ = 0;
    // The session thread owns the retry budget for this headset alone.
    // Never cache a desired state across a later disconnect.
    unsigned jack_retries_ = 0;
    DWORD jack_due_ = 0;
    void publish_jack(bool retry = false);
    std::atomic<bool> audio_ready_{false};

    // thread plumbing
    HANDLE stop_event_ = nullptr;
    std::thread main_, rx_, ev_, audio_thr_, stream_;
    std::mutex mu_;
    std::condition_variable cv_;
    std::deque<std::vector<uint8_t>> rx_q_;
    std::deque<Command> cmd_q_;
    std::atomic<bool> stopping_{false};
    std::atomic<bool> worker_active_{false};
    std::atomic<bool> pnp_quiescing_{false};
    std::atomic<bool> streaming_{false};
    std::atomic<bool> rx_active_{false};
    std::mutex lifecycle_mu_;
    HCMNOTIFICATION transport_notify_ = nullptr;
    HCMNOTIFICATION audio_notify_ = nullptr;

    // shared with the stream thread
    std::atomic<uint32_t> delay_report_us_{0};
    LiveStatus status_;
    std::mutex status_mu_;
};

}  // namespace oa2dp
