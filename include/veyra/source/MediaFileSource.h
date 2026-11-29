#pragma once

// MediaFileSource - local video file input (FFmpeg containers/codecs,
// including H.264/HEVC/AV1 and professional MOV codecs when the selected
// FFmpeg prefix provides their decoders)
// composing the product veyra_media libraries. No second decode
// implementation exists here: FFmpegDemuxer + FFmpegVideoDecoder do the
// work; this class owns contract translation (PTS/duration/color/flags/
// epoch) and the seek protocol.
// Forward declaration: the RPU parsed by libdovi from the EL stream (see the
// elDoviMeta_ member). FFmpeg owns the struct layout; only a pointer is stored here.
struct AVDOVIMetadata;

#include <chrono>
#include <cstdint>
#include <memory>
#include <string_view>

#include "veyra/media/DemuxSession.h"
#include "veyra/media/FFmpegDemuxer.h"
#include "veyra/pipeline/DoviCm4.h"   // custom (完整 C): creative anchors from libdovi
#include "veyra/media/FFmpegVideoDecoder.h"

#include <deque>
#include <map>
#include "veyra/media/FFmpegDeinterlacer.h"
#include "veyra/source/IFrameSource.h"

// FFmpeg's bitstream filter context (libavcodec/bsf.h). Forward-declared so this
// header keeps its existing include surface.
struct AVBSFContext;

namespace veyra::source {

class MediaFileSource final : public IFrameSource {
public:
    MediaFileSource() = default;
    ~MediaFileSource() override;

    MediaFileSource(const MediaFileSource&) = delete;
    MediaFileSource& operator=(const MediaFileSource&) = delete;

    bool open(const SourceOpenDesc& desc) override;
    const SourceInfo& info() const override { return info_; }
    SourceReadStatus read(pipeline::FramePacket& out, const AVFrame** decodedFrame) override;
    bool seek(const pipeline::Rational& targetSeconds) override;
    void close() noexcept override;

    uint64_t framesRead() const { return framesRead_; }
    uint64_t seekCount() const { return seekCount_; }
    uint64_t epoch() const { return epoch_; }
    const std::wstring& errorMessage() const { return errorMessage_; }

    // ---- network / server playback (#48) -----------------------------------------
    // The shared demux session the audio pipeline reads from too; null for local files.
    std::shared_ptr<media::DemuxSession> sharedSession() const { return demuxer_.session(); }
    // Zeroed (active=false) when the source does not go through a session.
    media::NetworkStats networkStats() const;
    // Playback position on the media timeline, written by the engine each turn so the
    // session knows how much is buffered ahead.
    void setPlaybackPositionMs(double ms);

private:
    pipeline::ColorDescription parseColor(const AVCodecParameters* params) const;
    bool fallbackToSoftware(std::string_view reason);
    void beginDiscontinuity();
    void resetCorruptionState();
    void startKeyframeWait();
    bool tolerateDecoderError();
    bool keepDamagedPicture(const AVFrame* frame);

    media::FFmpegDemuxer demuxer_;
    media::FFmpegVideoDecoder decoder_;
    media::FFmpegDeinterlacer deinterlacer_;
    // Custom (P5): Dolby Vision Profile 7 enhancement layer. The EL rides inside
    // each access unit as private NAL type 63, so a second decoder consumes the
    // same packets. Off unless the caller asks for it, so BL playback is byte
    // identical while this is still being brought up.
    media::FFmpegVideoDecoder elDecoder_;
    AVFrame* elFrame_ = nullptr;      // EL frame matched to the frame in flight (owned)
    // Custom (P5): decoded EL frames keyed by timestamp, waiting for their base frame.
    std::map<int64_t, AVFrame*> elByPts_;
    uint32_t elLastWidth_ = 0, elLastHeight_ = 0;   // last decoded EL extent
    // RPU parsed by libdovi straight from the enhancement layer. Some Dolby test
    // material (FEL_test_for_AVS) keeps the RPU there and ships no dovi_config, so
    // FFmpeg never exposes AV_FRAME_DATA_DOVI_METADATA for it.
    AVDOVIMetadata* elDoviMeta_ = nullptr;
    bool elDoviMetaValid_ = false;
    // Custom (完整 C): creative anchors parsed alongside the EL RPU.

    // Index of the enhancement layer when it travels as its own video stream
    // (Dolby test material); -1 when the layer rides inside the base packets.
    int elStreamIndex_ = -1;
    bool elFromStream_ = false;   // layer packets come from their own stream
    // Custom (P7): FFmpeg's dovi_split bitstream filter produces the enhancement
    // layer bitstream out of the same access units. When the container also
    // carries the EL's own parameter sets (Matroska hvcE, surfaced by libavformat
    // as AV_PKT_DATA_HEVC_CONF) this replaces the hand-written NAL walk and keeps
    // the EL decoder valid across seeks, because nothing has to be re-sniffed
    // from the stream. Without the hvcE record the built-in walk stays in use.
    AVBSFContext* elSplitter_ = nullptr;
    bool elSplitterActive_ = false;
    // Raw timestamp distance (stream time base ticks) still treated as the same
    // picture when pairing a base frame with its enhancement frame.
    int64_t elMatchTolerance_ = 0;
    // Consecutive RPUs that declare "no residual in this layer" (MEL).
    unsigned elMelStrikes_ = 0;
    bool elMelDrop_ = false;   // set in readBase(), consumed at the top of read()
    // Custom (P7): the RPU curve diagnosis is logged once per state change, not
    // once per frame. Reset on open and seek so a new position reports again.
    bool p7CurveReported_ = false;
    bool p7CurveReady_ = false;
    // Custom (P7): how many frames the mapping could / could not be evaluated for,
    // so a stream's mix of usable and refused RPUs is a number and not a guess.
    uint64_t p7CurveSupportedFrames_ = 0;
    uint64_t p7CurveRefusedFrames_ = 0;
    // Custom (P7): where the enhancement layer goes missing. `feedCalls` counts
    // access units offered to the splitter, `packetHits` the ones that carried EL
    // NALs, `forcedDeliveries` the base frames delivered without a layer - either
    // because the layer stream had already moved past them (the usual case on a
    // sparse stream) or because the queue could not wait any longer.
    uint64_t elFeedCalls_ = 0, elPacketHits_ = 0, elForcedDeliveries_ = 0;
    // Custom (DV extension blocks): record which levels the stream declares and,
    // when present, the L5 active-area rectangle. Descriptive only.
    bool doviExtReported_ = false;
    // A base frame held back while waiting for its EL counterpart (bounded wait).
    std::deque<std::pair<pipeline::FramePacket, AVFrame*>> baseWaiting_;
    // Custom (P7 fix): a base frame taken out of baseWaiting_ is a clone, so it
    // keeps one surface of the decoder's fixed d3d11va array checked out. The
    // caller only borrows it until its next read() (EngineController clones it
    // into cachedFrame first), so it is released at the top of that read().
    // Without that release one surface leaked per delivered frame until
    // avcodec_send_packet failed with ENOMEM (-12) and playback stopped.
    AVFrame* deliveredHeld_ = nullptr;
    std::vector<std::vector<uint8_t>> elParamSets_; // VPS/SPS/PPS of the EL, re-sent per AU
    bool elLayerEnabled_ = false;
    bool elLayerOpen_ = false;
    unsigned elLayerFrames_ = 0, elLayerMisses_ = 0;
    // Returns true when this packet actually carried enhancement layer data.
    bool feedEnhancementLayer(const AVPacket* packet);
    // Custom (P7): EL bitstream extraction. Both return an OWNED packet, or null
    // when this access unit carries no enhancement layer.
    bool openEnhancementSplitter(const AVCodecParameters* params);
    void closeEnhancementSplitter();
    AVPacket* splitEnhancementPacket(const AVPacket* packet);
    AVPacket* buildEnhancementPacket(const AVPacket* packet);
    bool openEnhancementDecoder(const AVCodecParameters* elParams, int timeBaseNum, int timeBaseDen);
    // Custom (P7): nearest enhancement frame within elMatchTolerance_, dropping
    // the ones whose base frame has already gone past.
    bool takeElNear(int64_t pts, AVFrame** outFrame);
    void dropStaleEl(int64_t oldestBasePts);
    SourceReadStatus readBase(pipeline::FramePacket& out, const AVFrame** decodedFrame);
    void drainElFrames();
    void closeEnhancementLayer();
    bool deinterlaceEnabled_=true,filterDraining_=false;
    pipeline::DoviFrameInfo doviFrameInfo{};   // Dolby Vision L1 (RPU), invalid unless present
    // Damaged data tolerance (network sources, MPEG-TS) and buffering reads.
    bool nonBlocking_=false,tolerant_=false,waitKeyframe_=false,pendingDiscontinuity_=false;
    // C 档：宽松参数是「严格打不开之后」才用的，这种情况下即使 desc.tolerateCorruption
    // 为 false 也要宽容播放，否则重试成功了却立刻因为一个坏包停住。
    // Tier C: lenient options were only used because the strict open failed. Playback must
    // stay tolerant then, even if desc.tolerateCorruption is false, or the successful retry
    // would stop on the first bad packet anyway.
    bool tolerantByFallback_=false;
    // 损坏文件容错：连续坏包时整段往后跳，而不是逐个丢弃。步长、次数都有界。
    // Damaged-file tolerance: jump past a whole bad stretch instead of dropping packets one by
    // one. Both the step and the attempt count are bounded.
    int damageJumpCount_=0;
    // 这条源是不是网络地址（http/https/rtsp...）。跳段逻辑要据此排除网络源。
    // Whether this source is a network address (http/https/rtsp...). Hole-skipping has to
    // exclude network sources.
    bool localNetworkSource_=false;
    // 解码器静默丢包时，靠这两个量判断「是不是正卡在空洞里」。
    // When the decoder silently drops packets these two tell us "we are stuck in a hole".
    uint64_t lastDroppedPackets_=0;
    uint64_t droppedInWindow_=0;
    std::chrono::steady_clock::time_point dropWindowStart_{};
    static constexpr int64_t kSkipStepUs_=30'000'000;   // 每次跳 30 秒
    static constexpr int kMaxDamageJumps=200;           // 最多跳 200 次（约 100 分钟素材）
    media::CorruptPolicy corruptPolicy_=media::CorruptPolicy::Conceal;
    uint64_t corruptPacketsSeen_=0,corruptFramesSeen_=0,decoderErrorsSeen_=0;
    std::chrono::steady_clock::time_point lastReadCall_{},noOutputSince_{},lastCorruptLog_{},lastForcedReconnect_{},errorWindowStart_{},waitKeyframeSince_{};
    unsigned errorsInWindow_=0;
    SourceInfo info_{};
    // Custom (issue #350): the "HLG auto-detect" switch for this source, kept here so
    // the per-frame colour write-back can re-apply it. parseColor() only reads the
    // stream, so the write-back would otherwise restore the SDR reading every frame
    // and the switch would look applied at open then silently do nothing.
    bool iptvHlg_ = false;
    uint64_t sequence_ = 0;
    uint64_t epoch_ = 1;
    uint64_t framesRead_ = 0;
    uint64_t ptsFallbacks_ = 0; // frames delivered with best_effort/dts timestamps
    uint64_t seekCount_ = 0;
    bool pendingSeekFlag_ = false;
    bool draining_ = false;
    bool eofSignalled_ = false;
    std::wstring errorMessage_;
    int64_t lastPtsUs_ = INT64_MIN;
    // After a mid-stream software fallback seeks back to a keyframe: frames up to
    // this PTS were already delivered by the hardware decoder and are skipped.
    int64_t resumeAfterUs_ = INT64_MIN;
    // Container start time in microseconds: PTS values are absolute, so subtracting
    // it makes frame timestamps media-relative (0..duration) like every other source.
    int64_t startTimeUs_ = 0;
    std::wstring path_;
    bool preferHardwareDecode_ = false;
    bool requireHardwareDecode_ = false; // "强制硬解": never fall back to software
    const std::atomic<bool>* cancelled_ = nullptr;
    // Custom (完整 C): creative anchors parsed alongside the EL RPU.
    pipeline::DoviCm4Info elDoviCm4_{};
    // One-shot report of the anchors actually parsed (custom, 完整 C).
    bool cm4Reported_ = false;
    // Custom (完整 C): the base packet keeps its RPU NAL (FFmpeg copies it into
    // frame side data but leaves the bytes in the bitstream), and libdovi is the
    // only path that exposes L8/L9. Parsed here once per packet.
    AVDOVIMetadata* cm4Meta_ = nullptr;
    pipeline::DoviCm4Info baseCm4_{};
    bool baseCm4Valid_ = false;
    void parseCm4FromBasePacket(const AVPacket* packet);
};

} // namespace veyra::source
