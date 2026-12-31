#include "movie_writer_avbridge.hpp"

#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

using namespace godot;

namespace {

constexpr const char *SETTING_VIDEO_CODEC   = "editor/movie_writer/avbridge/video_codec";
constexpr const char *SETTING_VIDEO_BITRATE = "editor/movie_writer/avbridge/video_bitrate_kbps";
constexpr const char *SETTING_AUDIO_BITRATE = "editor/movie_writer/avbridge/audio_bitrate_kbps";
constexpr const char *SETTING_HARDWARE      = "editor/movie_writer/avbridge/hardware_encoding";

// The recording is always stereo. Surround layouts are not portable across the
// avbridge backends, and Godot mixes down to stereo itself when asked for it.
constexpr int AUDIO_CHANNELS = 2;

constexpr const char *EXTENSIONS[] = { "mp4", "mov", "mkv", "webm" };

// Tried in this order when the codec setting is "Auto".
constexpr avb_video_codec AUTO_CODECS[] = {
    AVB_VIDEO_CODEC_H264,
    AVB_VIDEO_CODEC_VP9,
};

void add_setting(const char *p_name, const Variant &p_default, Variant::Type p_type,
                 PropertyHint p_hint, const char *p_hint_string) {
    ProjectSettings *settings = ProjectSettings::get_singleton();
    if (!settings->has_setting(p_name)) {
        settings->set_setting(p_name, p_default);
    }
    settings->set_initial_value(p_name, p_default);

    Dictionary info;
    info["name"]        = p_name;
    info["type"]        = p_type;
    info["hint"]        = p_hint;
    info["hint_string"] = p_hint_string;
    settings->add_property_info(info);
}

int get_int_setting(const char *p_name) {
    return (int)(int64_t)ProjectSettings::get_singleton()->get_setting_with_override(p_name);
}

// video_quality replaced mjpeg_quality during the 4.x series.
double get_video_quality() {
    ProjectSettings *settings = ProjectSettings::get_singleton();
    for (const char *name : { "editor/movie_writer/video_quality",
                              "editor/movie_writer/mjpeg_quality" }) {
        if (settings->has_setting(name)) {
            return CLAMP((double)settings->get_setting_with_override(name), 0.0, 1.0);
        }
    }
    return 0.75;
}

// Bits per pixel doubles every quarter of the quality range: 0.02 at 0.0, 0.16
// at the default 0.75 (about 20 Mbps for 1080p60), 0.32 at 1.0.
int bitrate_from_quality(int p_width, int p_height, int p_fps) {
    const double bits_per_pixel = 0.02 * Math::pow(2.0, get_video_quality() * 4.0);
    const double bitrate = (double)p_width * p_height * p_fps * bits_per_pixel;
    return (int)CLAMP(bitrate, 500e3, 200e6);
}

avb_encode_options make_options(int p_width, int p_height, int p_fps, int p_mix_rate) {
    avb_encode_options opts = avb_encode_options_default();
    opts.video.enable              = 1;
    opts.video.width               = p_width;
    opts.video.height              = p_height;
    opts.video.frame_rate          = p_fps;
    opts.video.input_format        = AVB_PIXEL_FORMAT_BGRA8; // Accepted by every backend.
    opts.video.input_memory        = AVB_VIDEO_MEMORY_CPU;
    opts.video.input_external_type = AVB_VIDEO_EXTERNAL_NONE;
    opts.video.hardware_policy     = AVB_HARDWARE_PREFER;
    opts.audio.enable              = 1;
    opts.audio.sample_rate         = p_mix_rate;
    opts.audio.channels            = AUDIO_CHANNELS;
    return opts;
}

// Pins AUTO codecs to ones the container of p_path takes, as the backends' own
// defaults (H.264 and AAC) ignore the container. Returns false, with the reason
// in r_message, when the backend cannot write the combination.
bool resolve_codecs(const String &p_path, avb_encode_options &r_opts, String &r_message) {
    const CharString path = p_path.utf8();
    const bool       auto_codec = r_opts.video.codec == AVB_VIDEO_CODEC_AUTO;

    for (avb_video_codec codec : AUTO_CODECS) {
        if (auto_codec) {
            r_opts.video.codec = codec;
        }
        avb_encoder_validation validation{};
        if (avb_encoder_validate_options(path.get_data(), &r_opts, &validation) == AVB_OK &&
            validation.ok) {
            r_opts.video.codec = validation.video_codec;
            r_opts.audio.codec = validation.audio_codec;
            return true;
        }
        r_message = validation.message ? validation.message : "unknown";
        if (!auto_codec) {
            break;
        }
    }
    return false;
}

} // namespace

MovieWriterAVBridge::~MovieWriterAVBridge() {
    _close_encoder();
}

void MovieWriterAVBridge::_bind_methods() {
    // Godot 4.7+ requires this method, but the 4.3 API this addon is built
    // against (GODOTCPP_DEFAULT_API_VERSION) does not know it. The hash is the one from the 4.7 extension API.
    BIND_VIRTUAL_METHOD(MovieWriterAVBridge, _get_supported_extensions, 1139954409);
}

void MovieWriterAVBridge::register_project_settings() {
    add_setting(SETTING_VIDEO_CODEC, 0, Variant::INT, PROPERTY_HINT_ENUM,
                "Auto:0,H.264:1,HEVC:2,VP8:3,VP9:4,AV1:5");
    add_setting(SETTING_VIDEO_BITRATE, 0, Variant::INT, PROPERTY_HINT_RANGE,
                "0,200000,1,or_greater,suffix:kbps");
    add_setting(SETTING_AUDIO_BITRATE, 192, Variant::INT, PROPERTY_HINT_RANGE,
                "0,512,1,suffix:kbps");
    add_setting(SETTING_HARDWARE, (int)AVB_HARDWARE_PREFER, Variant::INT, PROPERTY_HINT_ENUM,
                "Disabled:0,Prefer:1,Require:2");
}

uint32_t MovieWriterAVBridge::_get_audio_mix_rate() const {
    return (uint32_t)get_int_setting("editor/movie_writer/mix_rate");
}

AudioServer::SpeakerMode MovieWriterAVBridge::_get_audio_speaker_mode() const {
    return AudioServer::SPEAKER_MODE_STEREO;
}

PackedStringArray MovieWriterAVBridge::_get_supported_extensions() const {
    PackedStringArray result;
    for (const char *ext : EXTENSIONS) {
        avb_encode_options opts = make_options(1280, 720, 60, 48000);
        String message;
        if (resolve_codecs(String("movie.") + ext, opts, message)) {
            result.push_back(ext);
        }
    }
    return result;
}

bool MovieWriterAVBridge::_handles_file(const String &p_path) const {
    return _get_supported_extensions().has(p_path.get_extension().to_lower());
}

Error MovieWriterAVBridge::_write_begin(const Vector2i &p_movie_size, uint32_t p_fps,
                                        const String &p_base_path) {
    _close_encoder();

    const int mix_rate = (int)_get_audio_mix_rate();
    ERR_FAIL_COND_V(p_fps == 0 || mix_rate <= 0, ERR_INVALID_PARAMETER);

    _width       = p_movie_size.x & ~1;
    _height      = p_movie_size.y & ~1;
    _fps         = (int)p_fps;
    _frame_count = 0;
    // The engine hands over exactly this many audio frames with every image.
    _audio_frames_per_video_frame = mix_rate / _fps;

    // Like the built-in writers, treat relative paths as project-relative.
    String path = p_base_path.is_relative_path() ? "res://" + p_base_path : p_base_path;
    path = ProjectSettings::get_singleton()->globalize_path(path);

    const int video_kbps = get_int_setting(SETTING_VIDEO_BITRATE);
    avb_encode_options opts = make_options(_width, _height, _fps, mix_rate);
    opts.video.codec           = (avb_video_codec)get_int_setting(SETTING_VIDEO_CODEC);
    opts.video.bitrate         = video_kbps > 0
                                         ? (int)MIN((int64_t)video_kbps * 1000, (int64_t)INT32_MAX)
                                         : bitrate_from_quality(_width, _height, _fps);
    opts.video.hardware_policy = (avb_hardware_policy)get_int_setting(SETTING_HARDWARE);
    opts.audio.bitrate         = get_int_setting(SETTING_AUDIO_BITRATE) * 1000;

    String message;
    if (!resolve_codecs(path, opts, message)) {
        UtilityFunctions::push_error("[avbridge] cannot record to ", path, ": ", message);
        return ERR_UNAVAILABLE;
    }

    const avb_result res = avb_encoder_open(&_encoder, path.utf8().get_data(), &opts);
    if (res != AVB_OK) {
        return _fail("could not open the movie encoder for " + path, res);
    }

    UtilityFunctions::print("[avbridge] recording ", avb_video_codec_name(opts.video.codec), "/",
                            avb_audio_codec_name(opts.audio.codec), " at ",
                            opts.video.bitrate / 1000, " kbps to ", path);
    return OK;
}

Error MovieWriterAVBridge::_write_frame(const Ref<Image> &p_frame_image,
                                        const void *p_audio_frame_block) {
    // Opening or an earlier frame failed, which was reported then.
    if (!_encoder) {
        return ERR_UNCONFIGURED;
    }
    ERR_FAIL_COND_V(p_frame_image.is_null() || !p_audio_frame_block, ERR_INVALID_PARAMETER);

    if (p_frame_image->get_format() != Image::FORMAT_RGBA8) {
        p_frame_image->convert(Image::FORMAT_RGBA8);
    }
    const int src_width = p_frame_image->get_width();
    ERR_FAIL_COND_V(src_width < _width || p_frame_image->get_height() < _height,
                    ERR_INVALID_DATA);

    // Audio goes first so the muxer never waits for it while video is pushed.
    const int sample_count = _audio_frames_per_video_frame * AUDIO_CHANNELS;
    _audio.resize(sample_count);
    const int32_t *samples = static_cast<const int32_t *>(p_audio_frame_block);
    float         *pcm     = _audio.ptrw();
    for (int i = 0; i < sample_count; ++i) {
        pcm[i] = (float)samples[i] / 2147483648.0f;
    }
    avb_result res = avb_encoder_write_audio_f32(_encoder, pcm, _audio_frames_per_video_frame);
    if (res != AVB_OK) {
        return _fail("could not encode movie audio", res);
    }

    // RGBA -> opaque BGRA. The viewport's alpha means nothing in the movie.
    const PackedByteArray rgba = p_frame_image->get_data();
    _bgra.resize((int64_t)_width * _height * 4);
    uint8_t *bgra = _bgra.ptrw();
    for (int y = 0; y < _height; ++y) {
        const uint8_t *src = rgba.ptr() + (size_t)y * src_width * 4;
        uint8_t       *dst = bgra + (size_t)y * _width * 4;
        for (int x = 0; x < _width; ++x) {
            dst[x * 4 + 0] = src[x * 4 + 2];
            dst[x * 4 + 1] = src[x * 4 + 1];
            dst[x * 4 + 2] = src[x * 4 + 0];
            dst[x * 4 + 3] = 255;
        }
    }

    avb_video_frame frame{};
    frame.width           = _width;
    frame.height          = _height;
    frame.format          = AVB_PIXEL_FORMAT_BGRA8;
    frame.memory_type     = AVB_VIDEO_MEMORY_CPU;
    frame.external_type   = AVB_VIDEO_EXTERNAL_NONE;
    frame.plane_count     = 1;
    frame.plane_data[0]   = bgra;
    frame.plane_stride[0] = _width * 4;
    frame.data            = bgra;
    frame.stride          = _width * 4;
    frame.data_size       = (int)_bgra.size();
    frame.pts_sec         = (double)_frame_count / _fps;

    res = avb_encoder_write_video(_encoder, &frame, frame.pts_sec);
    if (res != AVB_OK) {
        return _fail("could not encode movie frame " + String::num_int64(_frame_count), res);
    }
    ++_frame_count;
    return OK;
}

void MovieWriterAVBridge::_write_end() {
    if (!_encoder) {
        return;
    }
    const avb_result res = avb_encoder_finish(_encoder);
    if (res != AVB_OK) {
        _fail("could not finalize the movie", res);
        return;
    }
    _close_encoder();
}

// Reports the error and drops the encoder: the engine ignores the returned
// error and keeps calling _write_frame, which then does nothing.
Error MovieWriterAVBridge::_fail(const String &p_what, avb_result p_result) {
    const char *err = _encoder ? avb_encoder_get_last_error(_encoder) : nullptr;
    UtilityFunctions::push_error("[avbridge] ", p_what, " (", avb_result_string(p_result), "): ",
                                 err ? err : "unknown", ". The movie file is incomplete.");
    _close_encoder();
    return FAILED;
}

void MovieWriterAVBridge::_close_encoder() {
    if (_encoder) {
        avb_encoder_close(_encoder);
        _encoder = nullptr;
    }
}
