#pragma once

#include <godot_cpp/classes/audio_server.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/movie_writer.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/vector2i.hpp>

#include <avbridge.h>

namespace godot {

// Records Godot's Movie Maker mode output (--write-movie / the editor's movie
// button) through an avbridge encoder. The container follows the file
// extension; which ones are offered depends on the platform backend.
class MovieWriterAVBridge : public MovieWriter {
    GDCLASS(MovieWriterAVBridge, MovieWriter)

public:
    ~MovieWriterAVBridge() override;

    // Adds the editor/movie_writer/avbridge/* project settings.
    static void register_project_settings();

    uint32_t _get_audio_mix_rate() const override;
    AudioServer::SpeakerMode _get_audio_speaker_mode() const override;
    bool  _handles_file(const String &p_path) const override;
    Error _write_begin(const Vector2i &p_movie_size, uint32_t p_fps,
                       const String &p_base_path) override;
    Error _write_frame(const Ref<Image> &p_frame_image,
                       const void *p_audio_frame_block) override;
    void  _write_end() override;

    // Virtual in Godot 4.7+ only, so not in the 4.3 API: bound by hand, without
    // `override` (see _bind_methods).
    PackedStringArray _get_supported_extensions() const;

protected:
    static void _bind_methods();

private:
    avb_encoder *_encoder = nullptr;

    // Encoded size: the movie size rounded down to even, as 4:2:0 requires.
    int _width  = 0;
    int _height = 0;
    int _fps    = 0;
    int _audio_frames_per_video_frame = 0;
    int64_t _frame_count = 0;

    PackedByteArray    _bgra;
    PackedFloat32Array _audio;

    Error _fail(const String &p_what, avb_result p_result);
    void  _close_encoder();
};

} // namespace godot
