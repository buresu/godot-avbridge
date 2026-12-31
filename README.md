# godot-avbridge

Godot video/audio playback and movie recording addon via GDExtension, powered by
[libavbridge](https://github.com/buresu/libavbridge).

libavbridge wraps the platform-native media stack (Media Foundation on Windows,
AVFoundation on macOS, GStreamer on Linux), so this addon plays common formats (H.264/HEVC/VP9 video, AAC/Opus audio in mp4/mov/webm/mkv) without bundling codec libraries.

## Usage

```gdscript
var stream := VideoStreamAVBridge.new()
stream.file = "res://video.mp4"   # or an absolute / user:// path
$VideoStreamPlayer.stream = stream
$VideoStreamPlayer.play()
```

With a RenderingDevice renderer, `VideoStreamAVBridge` requests NV12 frames,
uploads separate Y and UV textures, and converts them to RGBA with a compute
shader. Hardware decoding is preferred when the selected libavbridge backend
supports it. The current path still reads NV12 back to CPU memory before the
Godot texture upload; platform-native zero-copy import is planned separately.

Renderers without RenderingDevice support fall back to CPU-backed `RGBA8`.
Decoded audio is fed to the `VideoStreamPlayer` automatically.

## Movie Maker

The addon registers a `MovieWriter`, so Godot's
[Movie Maker mode](https://docs.godotengine.org/en/stable/tutorials/animation/creating_movies.html)
can record straight to a compressed video file. This needs Godot 4.5 or later;
older versions look for movie writers before they load extensions. Set the
output path in
**Project Settings > Editor > Movie Writer > Movie File**, or pass it on the
command line:

```
godot --path demo recording/recording.tscn --write-movie recording.mp4
```

The container follows the file extension:

| Extension | Default codecs | Platforms |
| --- | --- | --- |
| `.mp4`, `.mov` | H.264 / AAC | Windows, macOS, Linux |
| `.mkv` | H.264 / AAC | Linux |
| `.webm` | VP9 / Opus | Linux |

Settings under `editor/movie_writer/avbridge/` (enable *Advanced Settings*):

| Setting | Default | Description |
| --- | --- | --- |
| `video_codec` | Auto | Auto, H.264, HEVC, VP8, VP9 or AV1. The container and the system's encoders must support it. |
| `video_bitrate_kbps` | 0 | `0` derives it from the movie size, FPS and `editor/movie_writer/video_quality`. |
| `audio_bitrate_kbps` | 192 | `0` uses the encoder's default. |
| `hardware_encoding` | Prefer | Disabled, Prefer (falls back to software) or Require. |

Audio is always recorded in stereo, at `editor/movie_writer/mix_rate`. An odd
movie width or height is cropped by one pixel, as the codecs need even sizes.

## Demo

The `demo` project has one folder per feature. Build and install the addon
first (see below), then open the project in Godot.

- `playback/playback.tscn` (the main scene) opens a video file and plays it,
  with pause and seek.
- `recording/recording.tscn` is a five-second animation with sound. Open it,
  enable Movie Maker mode and choose **Run Current Scene**: it records itself to
  `demo/recording.mp4` and quits. The playback demo can open the result.

## Build

```
git clone --recursive https://github.com/buresu/godot-avbridge.git
cd godot-avbridge
mkdir build && cd build

# Linux / macOS
cmake -DCMAKE_BUILD_TYPE=[Debug|Release] ..
cmake --build . --target install

# Windows
cmake -G "Visual Studio 18 2026" ..
cmake --build . --config [Debug|Release] --target install
```

On Linux the GStreamer development files are needed to build
(`libgstreamer1.0-dev` and `libgstreamer-plugins-base1.0-dev` on
Debian/Ubuntu).

The build links libavbridge statically into a single shared object. The
GStreamer runtime libraries are loaded dynamically at play time and
must be installed on the target system (see the libavbridge README).

## Runtime dependencies (Linux)

GStreamer 1.x with the `base` and `good` plugin sets.  
Additional plugins are supported only if they and their dependencies are LGPL-compatible. GPL-licensed and non-free GStreamer plugins are not supported.  

Recording needs encoder plugins as well: WebM (VP9/Opus) works with the `base`
and `good` sets. H.264/AAC additionally needs `avenc_aac` (gst-libav) and an
H.264 encoder: `vah264enc` (VA-API hardware, from the `bad` set) or `x264enc`
(from the `ugly` set, GPL-licensed).

## License

MIT License
