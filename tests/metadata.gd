# Run from a scratch directory with Godot 4.8 and absolute paths:
# godot --headless --script /path/to/tests/metadata.gd -- /path/to/converter /path/to/input.ogg
extends SceneTree

var converter: String
var stream: AudioStreamOggVorbis
var prefix: String

func convert_stream(label: String, flags := 0) -> PackedByteArray:
	var path := prefix + label + ".oggvorbisstr"
	if ResourceSaver.save(stream, path, flags) != OK:
		push_error("Could not save " + label)
		return PackedByteArray()
	path = ProjectSettings.globalize_path(path)
	var output := []
	if OS.execute(converter, [path, path + ".wav"], output, true) != 0:
		push_error("%s failed: %s" % [label, output])
		return PackedByteArray()
	return FileAccess.get_file_as_bytes(path + ".wav")

func _init():
	var args := OS.get_cmdline_user_args()
	if args.size() != 2:
		quit(1)
		return
	converter = args[0]
	stream = AudioStreamOggVorbis.load_from_file(args[1])
	prefix = "res://metadata-" + str(OS.get_process_id()) + "-"
	if stream == null:
		quit(1)
		return
	stream.tags = {}
	var reference := convert_stream("plain")
	if reference.size() <= 44:
		quit(1)
		return
	stream.tags = {"artist": "Test", "title": "Été"}
	stream.loop = true
	stream.loop_offset = 0.1
	stream.bpm = 120
	stream.beat_count = 2
	stream.bar_beats = 3
	var ok := convert_stream("tags") == reference
	stream.set_meta("custom", {&"key": [
		Vector2.ONE, Vector3.ONE, Vector4.ONE, Vector2i.ONE, Vector3i.ONE, Vector4i.ONE,
		Rect2(), Rect2i(), Plane(), Quaternion(), AABB(), Basis(), Transform2D(),
		Transform3D(), Projection(), Color.RED, NodePath("/root/Music:volume_db"),
		PackedVector2Array([Vector2.ONE]), PackedVector3Array([Vector3.ONE]),
		PackedVector4Array([Vector4.ONE, Vector4.ZERO]), PackedColorArray([Color.BLUE]),
		PackedInt32Array([1]), PackedInt64Array([2]), PackedFloat32Array([3.5]),
		PackedFloat64Array([4.5]), {}
	]})
	# A following property catches skips that leave the reader misaligned.
	stream.set_meta("tail", "end")
	ok = convert_stream("custom") == reference and ok
	ok = convert_stream("big-endian", ResourceSaver.FLAG_SAVE_BIG_ENDIAN) == reference and ok
	stream.remove_meta("custom")
	var external_path := prefix + "external.tres"
	if ResourceSaver.save(Resource.new(), external_path) != OK:
		quit(1)
		return
	var external := load(external_path)
	if external == null or external.is_built_in():
		quit(1)
		return
	stream.set_meta("external", external)
	ok = convert_stream("external") == reference and ok
	if not ok:
		push_error("Metadata conversion did not match the reference WAV")
	quit(0 if ok else 1)
