# godot-avbridge

Video playback and movie recording for Godot 4.5+, powered by
[libavbridge](https://github.com/buresu/libavbridge).

It uses the media framework of each platform, so no codec libraries are bundled:

| Platform | Framework | Playback | Recording |
| --- | --- | --- | --- |
| Windows | Media Foundation | mp4, mov, ... | mp4, mov |
| macOS | AVFoundation | mp4, mov, ... | mp4, mov |
| Linux | GStreamer | mp4, mov, webm, mkv, ... | mp4, mov, webm, mkv |

Playable formats depend on the codecs installed on the system.

## Playback

```gdscript
var stream := VideoStreamAVBridge.new()
stream.file = "res://video.mp4"   # or an absolute / user:// path
$VideoStreamPlayer.stream = stream
$VideoStreamPlayer.play()
```

## Recording

Use Godot's
[Movie Maker mode](https://docs.godotengine.org/en/stable/tutorials/animation/creating_movies.html)
with one of the file extensions above:

```
godot --path demo recording/recording.tscn --write-movie recording.mp4
```

Codec, bitrate and hardware encoding can be changed in the project settings
under `editor/movie_writer/avbridge/`. Audio is recorded in stereo.

## Linux requirements

Install GStreamer 1.x with the `base` and `good` plugins. This is enough to
record webm. The other formats also need `avenc_aac` (`gst-libav`) and
`vah264enc` (`bad` plugins, VA-API hardware).

`x264enc` is used when there is no hardware encoder, but GPL-licensed and
non-free plugins are not officially supported.

## Build

On Linux, install the GStreamer development files first
(`libgstreamer1.0-dev` and `libgstreamer-plugins-base1.0-dev` on Debian/Ubuntu).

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

The addon is installed into `demo`, which has a playback and a recording scene.

## License

MIT License
