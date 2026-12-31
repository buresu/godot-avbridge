extends Node2D

# A short scene to record with Movie Maker mode. It quits by itself once the
# movie is complete; run normally, it loops and shows how to record it.

const DURATION := 5.0
const MIX_RATE := 48000
const NOTES: Array[float] = [261.63, 329.63, 392.0, 523.25] # C major arpeggio
const NOTE_LENGTH := 0.25

@onready var info_label: Label = $InfoLabel
@onready var audio_player: AudioStreamPlayer = $AudioStreamPlayer

var _recording := OS.has_feature("movie")
var _time := 0.0

func _ready() -> void:
	audio_player.stream = _create_melody()
	audio_player.play()

func _process(delta: float) -> void:
	_time += delta
	if _time >= DURATION:
		if _recording:
			# Quitting is what makes the engine finalize the movie file.
			audio_player.stop()
			get_tree().quit()
			return
		_time = fmod(_time, DURATION)

	if _recording:
		info_label.text = "Recording  %.2f / %.2f sec" % [_time, DURATION]
	else:
		info_label.text = "Not recording. Enable Movie Maker mode and run this scene again."
	queue_redraw()

func _draw() -> void:
	var size := get_viewport_rect().size
	var center := size * 0.5
	var progress := _time / DURATION

	draw_rect(Rect2(Vector2.ZERO, size), Color.from_hsv(progress, 0.5, 0.25))
	for i in 12:
		var angle := TAU * (i / 12.0 + progress)
		var radius := size.y * (0.28 + 0.06 * sin(TAU * (progress * 5.0 + i / 6.0)))
		draw_circle(center + Vector2.from_angle(angle) * radius, size.y * 0.04,
				Color.from_hsv(i / 12.0, 0.8, 1.0))
	draw_rect(Rect2(0.0, size.y - 12.0, size.x * progress, 12.0), Color.WHITE)

# Synthesizes the melody so that the demo needs no audio file.
func _create_melody() -> AudioStreamWAV:
	var frames := int(DURATION * MIX_RATE)
	var data := PackedByteArray()
	data.resize(frames * 2)
	for i in frames:
		var t := float(i) / MIX_RATE
		var note := int(t / NOTE_LENGTH)
		var envelope := 1.0 - fmod(t, NOTE_LENGTH) / NOTE_LENGTH
		var sample := sin(TAU * NOTES[note % NOTES.size()] * t) * envelope * 0.4
		data.encode_s16(i * 2, int(sample * 32767.0))

	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = MIX_RATE
	wav.loop_mode = AudioStreamWAV.LOOP_FORWARD
	wav.loop_end = frames
	wav.data = data
	return wav
