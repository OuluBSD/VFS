// Vfs/Storage header (API scaffold)
#ifndef _Vfs_Storage_VfsStorage_h_
#define _Vfs_Storage_VfsStorage_h_

#include <Core/Core.h>
#include <Vfs/Core/Core.h>
#include <Vfs/Overlay/Overlay.h>

NAMESPACE_UPP

struct VfsValue;

// Save/load per-file fragments; overlay index handled separately.
// Planned JSON schema (draft):
// {
//   "version": 1,
//   "pkg_hash": uint64,
//   "file_hash": uint64,
//   "root": Node
// }
// Node -> {
//   "id": string,
//   "type_hash": uint64,
//   "value": {...},        // Upp::Value or Ast payload; serialized via helpers
//   "ext": {...},          // VfsValueExt payload keyed by ext type_hash
//   "flags": uint32,
//   "children": [Node]
// }
// Value payload encodes whether it's Upp::Value, AstValue, or extension-defined.

bool VfsSaveFragment(const String& path, const VfsValue& fragment);
bool VfsLoadFragment(const String& path, VfsValue& out_fragment);

bool VfsSaveFragmentBinary(const String& path, const VfsValue& fragment);
bool VfsLoadFragmentBinary(const String& path, VfsValue& out_fragment);

// Back-compat loader for legacy IDE dumps (placeholder).
bool VfsLoadLegacy(const String& path, VfsValue& out_fragment);

// Overlay index captures which on-disk fragments contribute to a logical node.
struct OverlayNodeRecord : Moveable<OverlayNodeRecord> {
	String            path;
	Vector<SourceRef> sources;
	ValueMap          metadata; // Allows router metadata (and future data) without new schema tweaks.
};

struct VfsOverlayIndex : Moveable<VfsOverlayIndex> {
	Vector<OverlayNodeRecord> nodes;

	bool IsEmpty() const { return nodes.IsEmpty(); }
	void Clear() { nodes.Clear(); }
};

class OverlayIndexSink {
public:
	virtual ~OverlayIndexSink() {}
	virtual void AddRecord(const OverlayNodeRecord& record) = 0;
};

class OverlayIndexCollectorSink : public OverlayIndexSink {
public:
	explicit OverlayIndexCollectorSink(VfsOverlayIndex& dst) : target(dst) { target.Clear(); }

	void AddRecord(const OverlayNodeRecord& record) override {
		OverlayNodeRecord& rec = target.nodes.Add();
		rec.path = record.path;
		rec.sources <<= record.sources;
		rec.metadata = record.metadata;
	}

private:
	VfsOverlayIndex& target;
};

class OverlayIndexSinkMultiplexer : public OverlayIndexSink {
public:
	void AddSink(OverlayIndexSink& sink) { sinks.Add(&sink); }

	void AddRecord(const OverlayNodeRecord& record) override {
		for (OverlayIndexSink* sink : sinks)
			sink->AddRecord(record);
	}

private:
	Vector<OverlayIndexSink*> sinks;
};

class OverlayIndexChunkWriter : public OverlayIndexSink {
public:
	OverlayIndexChunkWriter();
	~OverlayIndexChunkWriter();

	bool Begin(const String& path);
	bool Finish();
	bool IsOpen() const;
	bool HasError() const { return error; }

	void AddRecord(const OverlayNodeRecord& record) override;

private:
	void CloseStream();

	One<FileOut> stream;
	bool         error = false;
};

bool VfsSaveOverlayIndex(const String& path, const VfsOverlayIndex& index);
bool VfsLoadOverlayIndex(const String& path, VfsOverlayIndex& out_index);

bool VfsSaveOverlayIndexBinary(const String& path, const VfsOverlayIndex& index);
bool VfsLoadOverlayIndexBinary(const String& path, VfsOverlayIndex& out_index);

bool VfsSaveOverlayIndexChunked(const String& path, const VfsValue& fragment);
bool VfsLoadOverlayIndexChunked(const String& path, VfsOverlayIndex& out_index);

// Helper to extract router overlay metadata from a fragment tree.
void BuildRouterOverlayIndex(const VfsValue& fragment, VfsOverlayIndex& out_index);
void BuildRouterOverlayIndex(const VfsValue& fragment, OverlayIndexSink& sink);

END_UPP_NAMESPACE

#endif
