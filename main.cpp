#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <ogg/ogg.h>
#include <vorbis/codec.h>

namespace {

// Godot's core/io/resource_format_binary.{h,cpp} uses its own Variant IDs.
constexpr uint32_t FORMAT_FLAG_UIDS = 2;
constexpr uint32_t FORMAT_FLAG_REAL_T_IS_DOUBLE = 4;
constexpr uint32_t FORMAT_FLAG_HAS_SCRIPT_CLASS = 8;
constexpr uint32_t RESERVED_FIELDS = 11;

constexpr uint32_t VARIANT_NIL = 1;
constexpr uint32_t VARIANT_BOOL = 2;
constexpr uint32_t VARIANT_INT = 3;
constexpr uint32_t VARIANT_FLOAT = 4;
constexpr uint32_t VARIANT_STRING = 5;
constexpr uint32_t VARIANT_VECTOR2 = 10;
constexpr uint32_t VARIANT_RECT2 = 11;
constexpr uint32_t VARIANT_VECTOR3 = 12;
constexpr uint32_t VARIANT_PLANE = 13;
constexpr uint32_t VARIANT_QUATERNION = 14;
constexpr uint32_t VARIANT_AABB = 15;
constexpr uint32_t VARIANT_BASIS = 16;
constexpr uint32_t VARIANT_TRANSFORM3D = 17;
constexpr uint32_t VARIANT_TRANSFORM2D = 18;
constexpr uint32_t VARIANT_COLOR = 20;
constexpr uint32_t VARIANT_NODE_PATH = 22;
constexpr uint32_t VARIANT_RID = 23;
constexpr uint32_t VARIANT_OBJECT = 24;
constexpr uint32_t VARIANT_DICTIONARY = 26;
constexpr uint32_t VARIANT_ARRAY = 30;
constexpr uint32_t VARIANT_PACKED_BYTE_ARRAY = 31;
constexpr uint32_t VARIANT_PACKED_INT32_ARRAY = 32;
constexpr uint32_t VARIANT_PACKED_FLOAT32_ARRAY = 33;
constexpr uint32_t VARIANT_PACKED_STRING_ARRAY = 34;
constexpr uint32_t VARIANT_PACKED_VECTOR3_ARRAY = 35;
constexpr uint32_t VARIANT_PACKED_COLOR_ARRAY = 36;
constexpr uint32_t VARIANT_PACKED_VECTOR2_ARRAY = 37;
constexpr uint32_t VARIANT_INT64 = 40;
constexpr uint32_t VARIANT_DOUBLE = 41;
constexpr uint32_t VARIANT_CALLABLE = 42;
constexpr uint32_t VARIANT_SIGNAL = 43;
constexpr uint32_t VARIANT_STRING_NAME = 44;
constexpr uint32_t VARIANT_VECTOR2I = 45;
constexpr uint32_t VARIANT_RECT2I = 46;
constexpr uint32_t VARIANT_VECTOR3I = 47;
constexpr uint32_t VARIANT_PACKED_INT64_ARRAY = 48;
constexpr uint32_t VARIANT_PACKED_FLOAT64_ARRAY = 49;
constexpr uint32_t VARIANT_VECTOR4 = 50;
constexpr uint32_t VARIANT_VECTOR4I = 51;
constexpr uint32_t VARIANT_PROJECTION = 52;
constexpr uint32_t VARIANT_PACKED_VECTOR4_ARRAY = 53;

constexpr uint32_t OBJECT_EMPTY = 0;
constexpr uint32_t OBJECT_EXTERNAL_RESOURCE = 1;
constexpr uint32_t OBJECT_INTERNAL_RESOURCE = 2;
constexpr uint32_t OBJECT_EXTERNAL_RESOURCE_INDEX = 3;

class ByteReader {
public:
	explicit ByteReader(std::vector<uint8_t> data) : data_(std::move(data)) {}

	void set_big_endian(bool value) { big_endian_ = value; }
	void set_real_is_double(bool value) { real_is_double_ = value; }

	size_t position() const { return pos_; }
	size_t size() const { return data_.size(); }

	void seek(size_t pos) {
		if (pos > data_.size()) {
			throw std::runtime_error("seek past end of file");
		}
		pos_ = pos;
	}

	void skip(size_t len) {
		ensure(len);
		pos_ += len;
	}

	void skip_elements(size_t count, size_t stride) {
		if (count > (size() - position()) / stride) {
			throw std::runtime_error("unexpected end of file");
		}
		pos_ += count * stride;
	}

	void skip_reals(size_t components, size_t count = 1) {
		skip_elements(count, components * (real_is_double_ ? 8 : 4));
	}

	uint8_t read_u8() {
		ensure(1);
		return data_[pos_++];
	}

	uint16_t read_u16() {
		uint16_t first = read_u8();
		uint16_t second = read_u8();
		return big_endian_ ? (first << 8) | second : first | (second << 8);
	}

	uint32_t read_u32() {
		ensure(4);
		uint32_t v = 0;
		if (big_endian_) {
			v = (static_cast<uint32_t>(data_[pos_]) << 24) |
				(static_cast<uint32_t>(data_[pos_ + 1]) << 16) |
				(static_cast<uint32_t>(data_[pos_ + 2]) << 8) |
				(static_cast<uint32_t>(data_[pos_ + 3]));
		} else {
			v = static_cast<uint32_t>(data_[pos_]) |
				(static_cast<uint32_t>(data_[pos_ + 1]) << 8) |
				(static_cast<uint32_t>(data_[pos_ + 2]) << 16) |
				(static_cast<uint32_t>(data_[pos_ + 3]) << 24);
		}
		pos_ += 4;
		return v;
	}

	uint64_t read_u64() {
		ensure(8);
		uint64_t v = 0;
		if (big_endian_) {
			for (int i = 0; i < 8; ++i) {
				v = (v << 8) | data_[pos_ + i];
			}
		} else {
			for (int i = 7; i >= 0; --i) {
				v = (v << 8) | data_[pos_ + i];
			}
		}
		pos_ += 8;
		return v;
	}

	int32_t read_i32() { return static_cast<int32_t>(read_u32()); }
	int64_t read_i64() { return static_cast<int64_t>(read_u64()); }

	float read_f32() {
		uint32_t v = read_u32();
		float f = 0.0f;
		std::memcpy(&f, &v, sizeof(float));
		return f;
	}

	double read_f64() {
		uint64_t v = read_u64();
		double d = 0.0;
		std::memcpy(&d, &v, sizeof(double));
		return d;
	}

	double read_real() {
		return real_is_double_ ? read_f64() : static_cast<double>(read_f32());
	}

	std::string read_string() {
		uint32_t len = read_u32();
		if (len == 0) {
			return std::string();
		}
		ensure(len);
		std::string s(reinterpret_cast<const char *>(&data_[pos_]), len);
		pos_ += len;
		if (!s.empty() && s.back() == '\0') {
			s.pop_back();
		}
		return s;
	}

	std::vector<uint8_t> read_bytes(size_t len) {
		ensure(len);
		std::vector<uint8_t> out(len);
		std::memcpy(out.data(), &data_[pos_], len);
		pos_ += len;
		return out;
	}

private:
	void ensure(size_t len) {
		if (len > data_.size() - pos_) {
			throw std::runtime_error("unexpected end of file");
		}
	}

	std::vector<uint8_t> data_;
	size_t pos_ = 0;
	bool big_endian_ = false;
	bool real_is_double_ = false;
};

struct PacketSequence {
	std::vector<std::vector<std::vector<uint8_t>>> pages;
	std::vector<int64_t> granule_positions;
	double sampling_rate = 0.0;
};

std::vector<uint8_t> read_file(const std::string &path) {
	std::ifstream input(path, std::ios::binary);
	if (!input) {
		throw std::runtime_error("failed to open input file");
	}
	input.seekg(0, std::ios::end);
	std::streamsize size = input.tellg();
	if (size < 0) {
		throw std::runtime_error("failed to get input file size");
	}
	input.seekg(0, std::ios::beg);
	std::vector<uint8_t> data(static_cast<size_t>(size));
	if (!input.read(reinterpret_cast<char *>(data.data()), size)) {
		throw std::runtime_error("failed to read input file");
	}
	return data;
}

void skip_variant_body(ByteReader &br, uint32_t type);

void skip_variant(ByteReader &br) {
	uint32_t type = br.read_u32();
	skip_variant_body(br, type);
}

void skip_variant_body(ByteReader &br, uint32_t type) {
	switch (type) {
		case VARIANT_NIL:
		case VARIANT_CALLABLE:
		case VARIANT_SIGNAL:
			return;
		case VARIANT_BOOL:
		case VARIANT_RID:
		case VARIANT_INT:
			br.read_u32();
			return;
		case VARIANT_INT64:
			br.read_u64();
			return;
		case VARIANT_FLOAT:
			br.read_real();
			return;
		case VARIANT_DOUBLE:
			br.read_f64();
			return;
		case VARIANT_STRING:
		case VARIANT_STRING_NAME:
			br.read_string();
			return;
		case VARIANT_VECTOR2:
			return br.skip_reals(2);
		case VARIANT_VECTOR3:
			return br.skip_reals(3);
		case VARIANT_RECT2:
		case VARIANT_VECTOR4:
		case VARIANT_PLANE:
		case VARIANT_QUATERNION:
			return br.skip_reals(4);
		case VARIANT_AABB:
		case VARIANT_TRANSFORM2D:
			return br.skip_reals(6);
		case VARIANT_BASIS:
			return br.skip_reals(9);
		case VARIANT_TRANSFORM3D:
			return br.skip_reals(12);
		case VARIANT_PROJECTION:
			return br.skip_reals(16);
		case VARIANT_VECTOR2I:
			return br.skip(8);
		case VARIANT_VECTOR3I:
			return br.skip(12);
		case VARIANT_RECT2I:
		case VARIANT_VECTOR4I:
		case VARIANT_COLOR: // Always four float32 components.
			return br.skip(16);
		case VARIANT_NODE_PATH: {
			// Godot 4 stores the absolute flag in the subname count.
			uint32_t names = br.read_u16();
			uint32_t subnames = br.read_u16() & 0x7FFF;
			for (uint32_t i = 0; i < names + subnames; ++i) {
				uint32_t id = br.read_u32();
				if (id & 0x80000000u) { // Inline string instead of a table index.
					br.skip(id & 0x7FFFFFFFu);
				}
			}
			return;
		}
		case VARIANT_ARRAY: {
			uint32_t len = br.read_u32() & 0x7FFFFFFF;
			for (uint32_t i = 0; i < len; ++i) {
				skip_variant(br);
			}
			return;
		}
		case VARIANT_DICTIONARY: {
			uint32_t len = br.read_u32() & 0x7FFFFFFF;
			for (uint32_t i = 0; i < len; ++i) {
				skip_variant(br); //key
				skip_variant(br); //value
			}
			return;
		}
		case VARIANT_PACKED_BYTE_ARRAY: {
			uint32_t len = br.read_u32();
			br.skip(len);
			uint32_t extra = (4 - (len % 4)) % 4;
			if (extra) {
				br.skip(extra);
			}
			return;
		}
		case VARIANT_PACKED_INT32_ARRAY:
		case VARIANT_PACKED_FLOAT32_ARRAY:
			return br.skip_elements(br.read_u32(), 4);
		case VARIANT_PACKED_STRING_ARRAY: {
			uint32_t len = br.read_u32();
			for (uint32_t i = 0; i < len; ++i) {
				br.read_string();
			}
			return;
		}
		case VARIANT_PACKED_VECTOR2_ARRAY:
			return br.skip_reals(2, br.read_u32());
		case VARIANT_PACKED_VECTOR3_ARRAY:
			return br.skip_reals(3, br.read_u32());
		case VARIANT_PACKED_VECTOR4_ARRAY:
			return br.skip_reals(4, br.read_u32());
		case VARIANT_PACKED_COLOR_ARRAY:
			return br.skip_elements(br.read_u32(), 16);
		case VARIANT_PACKED_INT64_ARRAY:
		case VARIANT_PACKED_FLOAT64_ARRAY:
			return br.skip_elements(br.read_u32(), 8);
		case VARIANT_OBJECT: {
			uint32_t objtype = br.read_u32();
			switch (objtype) {
				case OBJECT_EMPTY:
					return;
				case OBJECT_INTERNAL_RESOURCE:
				case OBJECT_EXTERNAL_RESOURCE_INDEX:
					br.read_u32();
					return;
				case OBJECT_EXTERNAL_RESOURCE:
					br.read_string();
					br.read_string();
					return;
				default:
					throw std::runtime_error("unsupported object type");
			}
		}
		default:
			throw std::runtime_error("unsupported variant type");
	}
}

std::vector<std::vector<std::vector<uint8_t>>> parse_packet_data(ByteReader &br) {
	uint32_t type = br.read_u32();
	if (type != VARIANT_ARRAY) {
		throw std::runtime_error("packet_data: expected ARRAY");
	}
	uint32_t page_count = br.read_u32() & 0x7FFFFFFF;
	std::vector<std::vector<std::vector<uint8_t>>> pages;
	pages.reserve(page_count);
	for (uint32_t page = 0; page < page_count; ++page) {
		uint32_t page_type = br.read_u32();
		if (page_type != VARIANT_ARRAY) {
			throw std::runtime_error("packet_data: expected page ARRAY");
		}
		uint32_t packet_count = br.read_u32() & 0x7FFFFFFF;
		std::vector<std::vector<uint8_t>> packets;
		packets.reserve(packet_count);
		for (uint32_t pkt = 0; pkt < packet_count; ++pkt) {
			uint32_t pkt_type = br.read_u32();
			if (pkt_type != VARIANT_PACKED_BYTE_ARRAY) {
				throw std::runtime_error("packet_data: expected PACKED_BYTE_ARRAY");
			}
			uint32_t len = br.read_u32();
			std::vector<uint8_t> data = br.read_bytes(len);
			uint32_t extra = (4 - (len % 4)) % 4;
			if (extra) {
				br.skip(extra);
			}
			packets.push_back(std::move(data));
		}
		pages.push_back(std::move(packets));
	}
	return pages;
}

std::vector<int64_t> parse_granule_positions(ByteReader &br) {
	uint32_t type = br.read_u32();
	if (type != VARIANT_PACKED_INT64_ARRAY) {
		throw std::runtime_error("granule_positions: expected PACKED_INT64_ARRAY");
	}
	uint32_t len = br.read_u32();
	std::vector<int64_t> values;
	values.reserve(len);
	for (uint32_t i = 0; i < len; ++i) {
		values.push_back(br.read_i64());
	}
	return values;
}

double parse_sampling_rate(ByteReader &br) {
	uint32_t type = br.read_u32();
	switch (type) {
		case VARIANT_FLOAT:
			return br.read_real();
		case VARIANT_DOUBLE:
			return br.read_f64();
		case VARIANT_INT:
			return static_cast<double>(br.read_i32());
		default:
			skip_variant_body(br, type);
			return 0.0;
	}
}

int parse_object_internal_index(ByteReader &br) {
	uint32_t type = br.read_u32();
	if (type != VARIANT_OBJECT) {
		skip_variant_body(br, type);
		return -1;
	}
	uint32_t objtype = br.read_u32();
	switch (objtype) {
		case OBJECT_INTERNAL_RESOURCE:
			return static_cast<int>(br.read_u32());
		case OBJECT_EXTERNAL_RESOURCE_INDEX:
			br.read_u32();
			return -1;
		case OBJECT_EXTERNAL_RESOURCE:
			br.read_string();
			br.read_string();
			return -1;
		case OBJECT_EMPTY:
			return -1;
		default:
			throw std::runtime_error("unsupported object type");
	}
}

PacketSequence load_oggvorbisstr(const std::string &path) {
	ByteReader br(read_file(path));

	char magic[4];
	for (int i = 0; i < 4; ++i) {
		magic[i] = static_cast<char>(br.read_u8());
	}

	if (std::string(magic, 4) == "RSCC") {
		throw std::runtime_error("compressed resources (RSCC) are not supported");
	}
	if (std::string(magic, 4) != "RSRC") {
		throw std::runtime_error("not a Godot RSRC resource");
	}

	uint32_t big_endian = br.read_u32();
	br.set_big_endian(big_endian != 0);
	br.read_u32(); // 64-bit flag (unused in current format)
	br.read_u32(); // version major
	br.read_u32(); // version minor
	br.read_u32(); // format version

	br.read_string(); // root class name
	br.read_u64();    // import metadata offset

	uint32_t format_flags = br.read_u32();
	br.set_real_is_double((format_flags & FORMAT_FLAG_REAL_T_IS_DOUBLE) != 0);

	br.read_u64(); // UID
	if (format_flags & FORMAT_FLAG_HAS_SCRIPT_CLASS) {
		br.read_string();
	}

	for (uint32_t i = 0; i < RESERVED_FIELDS; ++i) {
		br.read_u32();
	}

	uint32_t string_count = br.read_u32();
	std::vector<std::string> strings;
	strings.reserve(string_count);
	for (uint32_t i = 0; i < string_count; ++i) {
		strings.push_back(br.read_string());
	}

	uint32_t external_count = br.read_u32();
	for (uint32_t i = 0; i < external_count; ++i) {
		br.read_string();
		br.read_string();
		if (format_flags & FORMAT_FLAG_UIDS) {
			br.read_u64();
		}
	}

	uint32_t internal_count = br.read_u32();
	std::vector<size_t> offsets;
	offsets.reserve(internal_count);
	for (uint32_t i = 0; i < internal_count; ++i) {
		br.read_string();
		offsets.push_back(static_cast<size_t>(br.read_u64()));
	}

	std::vector<std::optional<PacketSequence>> sequences(internal_count);
	int audio_stream_index = -1;

	for (uint32_t idx = 0; idx < internal_count; ++idx) {
		br.seek(offsets[idx]);
		std::string type = br.read_string();
		uint32_t prop_count = br.read_u32();

		if (type == "OggPacketSequence") {
			PacketSequence seq;
			for (uint32_t p = 0; p < prop_count; ++p) {
				uint32_t name_idx = br.read_u32();
				if (name_idx >= strings.size()) {
					throw std::runtime_error("invalid string table index");
				}
				const std::string &name = strings[name_idx];
				if (name == "packet_data") {
					seq.pages = parse_packet_data(br);
				} else if (name == "granule_positions") {
					seq.granule_positions = parse_granule_positions(br);
				} else if (name == "sampling_rate") {
					seq.sampling_rate = parse_sampling_rate(br);
				} else {
					skip_variant(br);
				}
			}
			if (!seq.pages.empty()) {
				sequences[idx] = std::move(seq);
			}
		} else if (type == "AudioStreamOggVorbis") {
			for (uint32_t p = 0; p < prop_count; ++p) {
				uint32_t name_idx = br.read_u32();
				if (name_idx >= strings.size()) {
					throw std::runtime_error("invalid string table index");
				}
				const std::string &name = strings[name_idx];
				if (name == "packet_sequence") {
					audio_stream_index = parse_object_internal_index(br);
				} else {
					skip_variant(br);
				}
			}
		} else {
			// Unknown resource types are ignored; offsets are absolute.
			continue;
		}
	}

	if (audio_stream_index >= 0 &&
		audio_stream_index < static_cast<int>(sequences.size()) &&
		sequences[audio_stream_index].has_value()) {
		return std::move(sequences[audio_stream_index].value());
	}

	for (auto &seq : sequences) {
		if (seq.has_value()) {
			return std::move(seq.value());
		}
	}

	throw std::runtime_error("no OggPacketSequence found in resource");
}

struct PacketCursor {
	const PacketSequence &seq;
	size_t page_idx = 0;
	size_t packet_idx = 0;
	int64_t packet_no = 0;
	size_t last_page = 0;
	size_t last_packet = 0;
	bool has_packets = false;

	explicit PacketCursor(const PacketSequence &s) : seq(s) {
		for (size_t i = seq.pages.size(); i-- > 0;) {
			if (!seq.pages[i].empty()) {
				last_page = i;
				last_packet = seq.pages[i].size() - 1;
				has_packets = true;
				break;
			}
		}
	}

	bool next(ogg_packet &out) {
		if (!has_packets) {
			return false;
		}
		while (page_idx < seq.pages.size() &&
			   packet_idx >= seq.pages[page_idx].size()) {
			packet_idx = 0;
			++page_idx;
		}
		if (page_idx >= seq.pages.size()) {
			return false;
		}

		const auto &packet = seq.pages[page_idx][packet_idx];
		out.packet = const_cast<unsigned char *>(packet.data());
		out.bytes = static_cast<long>(packet.size());
		out.b_o_s = (packet_no == 0) ? 1 : 0;
		out.e_o_s = (page_idx == last_page && packet_idx == last_packet) ? 1 : 0;
		out.granulepos = (packet_idx + 1 == seq.pages[page_idx].size())
							 ? seq.granule_positions[page_idx]
							 : -1;
		out.packetno = packet_no;

		++packet_no;
		++packet_idx;
		return true;
	}
};

class WavWriter {
public:
	WavWriter(const std::string &path, int channels, int sample_rate)
		: channels_(channels), sample_rate_(sample_rate) {
		out_.open(path, std::ios::binary);
		if (!out_) {
			throw std::runtime_error("failed to open output file");
		}
		write_placeholder_header();
	}

	void write_samples(const int16_t *data, size_t count) {
		out_.write(reinterpret_cast<const char *>(data),
				   static_cast<std::streamsize>(count * sizeof(int16_t)));
		data_bytes_ += count * sizeof(int16_t);
	}

	void finalize() {
		if (data_bytes_ > std::numeric_limits<uint32_t>::max()) {
			throw std::runtime_error("WAV file too large for 32-bit header");
		}

		out_.seekp(0, std::ios::beg);
		write_header(static_cast<uint32_t>(data_bytes_));
		out_.close();
	}

private:
	void write_u16(uint16_t value) {
		char buf[2] = {static_cast<char>(value & 0xFF),
					   static_cast<char>((value >> 8) & 0xFF)};
		out_.write(buf, 2);
	}

	void write_u32(uint32_t value) {
		char buf[4] = {static_cast<char>(value & 0xFF),
					   static_cast<char>((value >> 8) & 0xFF),
					   static_cast<char>((value >> 16) & 0xFF),
					   static_cast<char>((value >> 24) & 0xFF)};
		out_.write(buf, 4);
	}

	void write_placeholder_header() {
		for (int i = 0; i < 44; ++i) {
			out_.put(0);
		}
	}

	void write_header(uint32_t data_bytes) {
		uint32_t riff_size = 36 + data_bytes;
		uint32_t byte_rate = sample_rate_ * channels_ * 2;
		uint16_t block_align = static_cast<uint16_t>(channels_ * 2);

		out_.write("RIFF", 4);
		write_u32(riff_size);
		out_.write("WAVE", 4);
		out_.write("fmt ", 4);
		write_u32(16);
		write_u16(1);
		write_u16(static_cast<uint16_t>(channels_));
		write_u32(static_cast<uint32_t>(sample_rate_));
		write_u32(byte_rate);
		write_u16(block_align);
		write_u16(16);
		out_.write("data", 4);
		write_u32(data_bytes);
	}

	std::ofstream out_;
	int channels_ = 0;
	int sample_rate_ = 0;
	uint64_t data_bytes_ = 0;
};

int16_t float_to_i16(float value) {
	value = std::max(-1.0f, std::min(1.0f, value));
	if (value <= -1.0f) {
		return static_cast<int16_t>(-32768);
	}
	return static_cast<int16_t>(std::lrintf(value * 32767.0f));
}

void decode_to_wav(const PacketSequence &seq, const std::string &output_path) {
	if (seq.pages.empty() || seq.granule_positions.empty()) {
		throw std::runtime_error("packet sequence is empty");
	}
	if (seq.pages.size() != seq.granule_positions.size()) {
		throw std::runtime_error("packet_data and granule_positions size mismatch");
	}

	vorbis_info info;
	vorbis_comment comment;
	vorbis_dsp_state dsp;
	vorbis_block block;

	vorbis_info_init(&info);
	vorbis_comment_init(&comment);

	PacketCursor cursor(seq);
	ogg_packet packet;

	for (int i = 0; i < 3; ++i) {
		if (!cursor.next(packet)) {
			throw std::runtime_error("missing vorbis header packets");
		}
		if (vorbis_synthesis_headerin(&info, &comment, &packet) != 0) {
			throw std::runtime_error("invalid vorbis header");
		}
	}

	if (vorbis_synthesis_init(&dsp, &info) != 0) {
		throw std::runtime_error("vorbis_synthesis_init failed");
	}
	vorbis_block_init(&dsp, &block);

	if (info.channels <= 0 || info.rate <= 0) {
		throw std::runtime_error("invalid vorbis stream parameters");
	}

	WavWriter writer(output_path, info.channels, info.rate);
	std::vector<int16_t> interleaved;

	while (cursor.next(packet)) {
		if (vorbis_synthesis(&block, &packet) == 0) {
			vorbis_synthesis_blockin(&dsp, &block);
		}

		float **pcm = nullptr;
		int samples = 0;
		while ((samples = vorbis_synthesis_pcmout(&dsp, &pcm)) > 0) {
			size_t total = static_cast<size_t>(samples) * info.channels;
			interleaved.resize(total);
			for (int i = 0; i < samples; ++i) {
				for (int ch = 0; ch < info.channels; ++ch) {
					interleaved[static_cast<size_t>(i) * info.channels + ch] =
						float_to_i16(pcm[ch][i]);
				}
			}
			writer.write_samples(interleaved.data(), interleaved.size());
			vorbis_synthesis_read(&dsp, samples);
		}
	}

	writer.finalize();

	vorbis_block_clear(&block);
	vorbis_dsp_clear(&dsp);
	vorbis_comment_clear(&comment);
	vorbis_info_clear(&info);
}

} // namespace

int main(int argc, char **argv) {
	if (argc != 3) {
		std::cerr << "Usage: oggvorbisstr-to-wav <input.oggvorbisstr> <output.wav>\n";
		return 1;
	}

	try {
		PacketSequence seq = load_oggvorbisstr(argv[1]);
		decode_to_wav(seq, argv[2]);
	} catch (const std::exception &ex) {
		std::cerr << "Error: " << ex.what() << "\n";
		return 1;
	}

	return 0;
}
