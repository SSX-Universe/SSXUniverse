// Plays a game module's frames through the RHI (gfx_player.h). The fixed-function state of each draw becomes a
// pipeline (cached by state), its sampling a sampler (cached), and the frame's passes render passes into the
// frame's targets. The frame is rendered at renderScale times its own size.
//
// RHI use and the software backend: everything here is triangles and lines with blending, depth testing and
// sampling, which a CPU rasteriser can do; the shaders are small enough to have hand-written CPU versions.
#include "ssx/host/gfx_player.h"

#include "picture_loader.h"
#include "ssx/core/log.h"
#include "ssx/platform/file_part.h"
#include "ssx/platform/system_info.h"
#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

SSX_DECLARE_SHADER(game_draw)
SSX_DECLARE_SHADER(game_skin)
SSX_DECLARE_SHADER(game_maps)
SSX_DECLARE_SHADER(game_relief)
SSX_DECLARE_SHADER(game_relief_strip)
SSX_DECLARE_SHADER(game_post)
SSX_DECLARE_SHADER(game_fog)
SSX_DECLARE_SHADER(game_visible)

namespace ssx::host {
namespace {

constexpr rhi::Format kColourFormat = rhi::Format::RGBA8_Unorm;
constexpr rhi::Format kDepthFormat = rhi::Format::D32_Float;

// The shaders' uniform blocks (host/shaders/*.hlsl), 16-byte multiples.
struct DrawUniforms {
  i32 textured;
  i32 combine;
  i32 textureAlpha;
  i32 lightmap;
  i32 alphaTest;
  float alphaRef;
  float colourScale;
  float alphaScale;
  i32 rgbFromAlpha;
  i32 destAlphaTest;
  float textureScale;
  float unused;
};
static_assert(sizeof(DrawUniforms) % 16 == 0);

struct PostUniforms {
  float scale[4];
  float add[4];
  float fill[4];
  i32 mode;
  float unused[3];
  float look[4];
};
static_assert(sizeof(PostUniforms) % 16 == 0);

struct FogUniforms {
  float indexScale;
  float nearIndex;
  float farIndex;
  float exponent;
  float density;
  float colour[3];
  float reversed;  // as VisibleUniforms'
  float unused[3];
};
static_assert(sizeof(FogUniforms) % 16 == 0);

struct VisibleUniforms {
  float rect[4];
  float bounds[4];
  float depth;
  float scale;
  float reversed;  // 1 when the frame's depth is 1 near .. 0 far
  float shrinks;
  float centre[2];
  float none, full;
};
static_assert(sizeof(VisibleUniforms) % 16 == 0);

// Where a skin's rows are (SsxGfxSkin), and its mesh's morphs in their buffer.
struct SkinUniforms {
  u32 bones;
  u32 boneCount;
  u32 light;
  u32 sphere;
  u32 weights;
  u32 morphs;
  u32 morphCount;
  u32 lamps;
  u32 lampCount;
  u32 vertexColours;
  float uvOffset[2];
  float colour[4];
  u32 blended;
  float origin[3];
  u32 eye;
  u32 unused[3];
};
static_assert(sizeof(SkinUniforms) % 16 == 0);

// A skin's lamps for the fragment shader, where the texture has maps.
constexpr u32 kMapLamps = 4;
struct MapUniforms {
  float rows[1 + kMapLamps * 2][4];
  i32 lamps;
  i32 bump;
  i32 gloss;
  i32 strongest;  // which lamp is
};
static_assert(sizeof(MapUniforms) % 16 == 0);

enum class Program : u8 { Draw, DrawVisible, DrawRelief, DrawSkin, DrawMaps, DrawSkinRelief, Post, Fog };

// Everything a pipeline depends on, packed for hashing.
struct PipelineKey {
  Program program = Program::Draw;
  bool lines = false;
  bool blend = false;
  rhi::BlendState blendState;
  rhi::DepthState depth;
  rhi::Format colour = kColourFormat;
  rhi::Format depthFormat = rhi::Format::Undefined;

  u64 Pack() const {
    u64 k = static_cast<u64>(program);
    auto put = [&k](u64 v, int bits) { k = (k << bits) | v; };
    put(lines, 1);
    put(blend, 1);
    put(static_cast<u64>(blendState.colorOp), 3);
    put(static_cast<u64>(blendState.srcColor), 4);
    put(static_cast<u64>(blendState.dstColor), 4);
    put(static_cast<u64>(blendState.alphaOp), 3);
    put(static_cast<u64>(blendState.srcAlpha), 4);
    put(static_cast<u64>(blendState.dstAlpha), 4);
    put(depth.test, 1);
    put(depth.write, 1);
    put(static_cast<u64>(depth.compare), 3);
    put(static_cast<u64>(colour), 4);
    put(static_cast<u64>(depthFormat), 4);
    return k;
  }
};

rhi::BlendFactor ToRhi(u8 f) {
  switch (f) {
    case SSX_GFX_BLEND_ZERO: return rhi::BlendFactor::Zero;
    case SSX_GFX_BLEND_ONE: return rhi::BlendFactor::One;
    case SSX_GFX_BLEND_SRC_ALPHA: return rhi::BlendFactor::SrcAlpha;
    case SSX_GFX_BLEND_ONE_MINUS_SRC_ALPHA: return rhi::BlendFactor::OneMinusSrcAlpha;
    case SSX_GFX_BLEND_DST_ALPHA: return rhi::BlendFactor::DstAlpha;
    case SSX_GFX_BLEND_ONE_MINUS_DST_ALPHA: return rhi::BlendFactor::OneMinusDstAlpha;
    case SSX_GFX_BLEND_DST_COLOR: return rhi::BlendFactor::DstColor;
    case SSX_GFX_BLEND_CONSTANT: return rhi::BlendFactor::Constant;
    case SSX_GFX_BLEND_ONE_MINUS_CONSTANT: return rhi::BlendFactor::OneMinusConstant;
    default: return rhi::BlendFactor::One;
  }
}

rhi::BlendOp ToRhiOp(u8 op) {
  switch (op) {
    case SSX_GFX_BLEND_SUBTRACT: return rhi::BlendOp::Subtract;
    case SSX_GFX_BLEND_REVERSE_SUBTRACT: return rhi::BlendOp::ReverseSubtract;
    default: return rhi::BlendOp::Add;
  }
}

rhi::CompareOp ToRhiCompare(u8 c) {
  switch (c) {
    case SSX_GFX_COMPARE_NEVER: return rhi::CompareOp::Never;
    case SSX_GFX_COMPARE_LESS: return rhi::CompareOp::Less;
    case SSX_GFX_COMPARE_LESS_EQUAL: return rhi::CompareOp::LessOrEqual;
    case SSX_GFX_COMPARE_GREATER: return rhi::CompareOp::Greater;
    case SSX_GFX_COMPARE_GREATER_EQUAL: return rhi::CompareOp::GreaterOrEqual;
    case SSX_GFX_COMPARE_EQUAL: return rhi::CompareOp::Equal;
    case SSX_GFX_COMPARE_NOT_EQUAL: return rhi::CompareOp::NotEqual;
    default: return rhi::CompareOp::Always;
  }
}

bool UsesConstant(u8 f) { return f == SSX_GFX_BLEND_CONSTANT || f == SSX_GFX_BLEND_ONE_MINUS_CONSTANT; }

// Which stretches of a buffer's items are free.
class FreeRanges {
public:
  FreeRanges(u32 first, u32 count) { free_.push_back({first, count}); }

  // Where `count` items fit, or kNone.
  static constexpr u32 kNone = 0xFFFFFFFFu;
  u32 Take(u32 count) {
    for (size_t i = 0; i < free_.size(); ++i) {
      Range& r = free_[i];
      if (r.count < count) continue;
      const u32 at = r.first;
      r.first += count;
      r.count -= count;
      if (r.count == 0) free_.erase(free_.begin() + static_cast<std::ptrdiff_t>(i));
      return at;
    }
    return kNone;
  }

  void Give(u32 first, u32 count) {
    if (count == 0) return;
    auto next = std::lower_bound(free_.begin(), free_.end(), first, [](const Range& r, u32 at) { return r.first < at; });
    const bool joinsNext = next != free_.end() && first + count == next->first;
    if (next != free_.begin() && std::prev(next)->first + std::prev(next)->count == first) {
      auto before = std::prev(next);
      before->count += count;
      if (joinsNext) {
        before->count += next->count;
        free_.erase(next);
      }
    } else if (joinsNext) {
      next->first = first;
      next->count += count;
    } else {
      free_.insert(next, {first, count});
    }
  }

private:
  struct Range {
    u32 first, count;
  };
  std::vector<Range> free_;  // in order, never two that touch
};

// A buffer whose contents stay from frame to frame, with a copy here; only what changed is sent.
template <class T>
struct Kept {
  rhi::BufferHandle buffer;
  std::vector<T> data;
  // Its first item is never given out: from the start, the RHI takes an upload as the whole buffer's new contents.
  FreeRanges free;

  Kept(rhi::Device& device, u32 count, rhi::BufferUsage usage, const char* name) : data(count), free(1, count - 1) {
    buffer = device.CreateBuffer({.size = u64{count} * sizeof(T), .usage = usage, .debugName = name});
  }

  void Put(u32 at, const T* from, u32 count) {
    std::copy(from, from + count, data.begin() + at);
    // A mesh made after another mostly lies behind it; a small gap is cheaper sent than left out.
    if (!changed_.empty() && at >= changed_.back().from && at <= changed_.back().to + kGap) {
      changed_.back().to = std::max(changed_.back().to, at + count);
    } else {
      changed_.push_back({at, at + count});
    }
  }

  void Upload(rhi::CommandList& cl) {
    for (const Changed& c : changed_) cl.UploadBuffer(buffer, u64{c.from} * sizeof(T), data.data() + c.from, size_t{c.to - c.from} * sizeof(T));
    changed_.clear();
  }

private:
  static constexpr u32 kGap = 256;
  struct Changed {
    u32 from, to;
  };
  std::vector<Changed> changed_;
};

struct Row {
  float v[4];
};

// Buffers that hold many meshes.
struct MeshPage {
  Kept<SsxGfxMeshVertex> vertices;
  Kept<u32> indices;
  u32 meshes = 0;

  MeshPage(rhi::Device& device, u32 vertexCount, u32 indexCount)
      : vertices(device, vertexCount, rhi::BufferUsage::Vertex, "game mesh vertices"),
        indices(device, indexCount, rhi::BufferUsage::Index, "game mesh indices") {}
};

struct Mesh {
  u32 vertexCount = 0;  // 0: there is none
  u32 indexCount = 0;
  u32 morphCount = 0;
  u32 firstVertex = 0, firstIndex = 0, firstMorph = 0;
  MeshPage* page = nullptr;
};

// The module's meshes. They come and go all the time as a course streams in, so they lie in pages: more room is another
// page, one that is empty goes, and nothing ever has to be moved or sent again.
class MeshStore {
public:
  explicit MeshStore(rhi::Device& device) : device_(device) {}
  ~MeshStore() { Clear(); }

  void Clear() {
    for (const auto& p : pages_) Destroy(*p);
    pages_.clear();
    meshes_.clear();
    if (morphs_) device_.DestroyBuffer(morphs_->buffer);
    morphs_.reset();
    morphsUsed_ = 0;
  }

  void Apply(rhi::CommandList& cl, const SsxGfxFrame& frame) {
    for (u32 i = 0; i < frame.mesh_count; ++i) Apply(frame.meshes[i]);
    if (frame.mesh_count > 0) {
      std::erase_if(pages_, [&](const std::unique_ptr<MeshPage>& p) {
        if (p->meshes > 0) return false;
        Destroy(*p);
        return true;
      });
    }
    for (const auto& p : pages_) {
      p->vertices.Upload(cl);
      p->indices.Upload(cl);
    }
    if (!morphs_) MakeMorphs(1);  // the shader's slot can't be empty
    morphs_->Upload(cl);
  }

  const Mesh* Get(i32 id) const {
    if (id < 0 || static_cast<size_t>(id) >= meshes_.size()) return nullptr;
    const Mesh& m = meshes_[static_cast<size_t>(id)];
    return m.vertexCount > 0 ? &m : nullptr;
  }

  rhi::BufferHandle Morphs() const { return morphs_ ? morphs_->buffer : rhi::BufferHandle{}; }

private:
  static constexpr u32 kPageVertices = 32768, kPageIndices = 98304;
  static constexpr u32 kFewestMorphs = 4096;

  void Destroy(MeshPage& p) {
    device_.DestroyBuffer(p.vertices.buffer);
    device_.DestroyBuffer(p.indices.buffer);
  }

  void Apply(const SsxGfxMeshCommand& c) {
    if (c.id < 0) return;
    const size_t id = static_cast<size_t>(c.id);
    if (id >= meshes_.size()) {
      if (c.vertex_count == 0) return;
      meshes_.resize(id + 1);
    }
    Mesh& m = meshes_[id];
    if (m.page) {
      m.page->vertices.free.Give(m.firstVertex, m.vertexCount);
      m.page->indices.free.Give(m.firstIndex, m.indexCount);
      --m.page->meshes;
      if (m.morphCount) {
        morphs_->free.Give(m.firstMorph, m.vertexCount * m.morphCount);
        morphsUsed_ -= m.vertexCount * m.morphCount;
      }
    }
    m = {};
    if (c.vertex_count == 0 || c.index_count == 0) return;
    for (u32 i = 0; i < c.index_count; ++i) {
      if (c.indices[i] >= c.vertex_count) return;
    }
    // The first page with room for both.
    u32 vertex = FreeRanges::kNone, index = FreeRanges::kNone;
    MeshPage* page = nullptr;
    for (const auto& p : pages_) {
      vertex = p->vertices.free.Take(c.vertex_count);
      if (vertex == FreeRanges::kNone) continue;
      index = p->indices.free.Take(c.index_count);
      if (index != FreeRanges::kNone) {
        page = p.get();
        break;
      }
      p->vertices.free.Give(vertex, c.vertex_count);
    }
    if (!page) {
      pages_.push_back(std::make_unique<MeshPage>(device_, std::max(kPageVertices, c.vertex_count + 1), std::max(kPageIndices, c.index_count + 1)));
      page = pages_.back().get();
      vertex = page->vertices.free.Take(c.vertex_count);
      index = page->indices.free.Take(c.index_count);
    }
    m.page = page;
    ++page->meshes;
    m.vertexCount = c.vertex_count;
    m.indexCount = c.index_count;
    m.firstVertex = vertex;
    m.firstIndex = index;
    page->vertices.Put(vertex, c.vertices, c.vertex_count);
    page->indices.Put(index, c.indices, c.index_count);
    if (c.morph_count > 0) {
      const u32 rows = c.vertex_count * c.morph_count;
      u32 at = morphs_ ? morphs_->free.Take(rows) : FreeRanges::kNone;
      if (at == FreeRanges::kNone) {
        MakeMorphs(rows);
        at = morphs_->free.Take(rows);
      }
      morphs_->Put(at, reinterpret_cast<const Row*>(c.morphs), rows);
      morphsUsed_ += rows;
      m.firstMorph = at;
      m.morphCount = c.morph_count;
    }
  }

  // A new buffer for the morphs there are, one after another, with as much room again (and for more). The shader sees one
  // buffer of them, and only a few heads have any, so these aren't in pages.
  void MakeMorphs(u32 more) {
    auto made = std::make_unique<Kept<Row>>(device_, std::max((morphsUsed_ + more) * 2 + 1, kFewestMorphs), rhi::BufferUsage::Storage, "game mesh morphs");
    for (Mesh& m : meshes_) {
      if (m.morphCount == 0) continue;
      const u32 rows = m.vertexCount * m.morphCount, at = made->free.Take(rows);
      made->Put(at, &morphs_->data[m.firstMorph], rows);
      m.firstMorph = at;
    }
    if (morphs_) device_.DestroyBuffer(morphs_->buffer);
    morphs_ = std::move(made);
  }

  rhi::Device& device_;
  std::vector<Mesh> meshes_;
  std::vector<std::unique_ptr<MeshPage>> pages_;
  std::unique_ptr<Kept<Row>> morphs_;
  u32 morphsUsed_ = 0;
};

// How many levels a texture has down to one pixel.
u32 Levels(i32 width, i32 height) { return 1 + static_cast<u32>(std::floor(std::log2(static_cast<double>(std::max(width, height))))); }

struct GameTexture {
  rhi::TextureHandle handle;
  i32 width = 0;
  i32 height = 0;
  bool renderTarget = false;
  i32 scale = 1;  // render targets are made renderScale times the module's size, like the frame
  bool mipmaps = false;
  // A mod's picture that is shown in place of the game's pixels, or will be.
  u64 ticket = 0;       // 0: none
  std::string picture;  // Wanted of the command
  float across = 1, down = 1;
  float brightness = 1;   // of the picture, for the shader
  u64 pictureMemory = 0;  // once it is there
  // A mod's maps over it (SsxGfxTextureCommand::bump and gloss).
  struct Map {
    rhi::TextureHandle handle;  // once it is there
    u64 ticket = 0;
    u64 memory = 0;
  };
  Map bump, gloss;
  std::string maps;  // the two paths that were asked for

  bool HasMaps() const { return bump.handle || gloss.handle; }
};

// What a picture that is on its way is for.
struct PictureUse {
  enum class Kind : u8 { Picture, Bump, Gloss };
  i32 texture = 0;
  Kind kind = Kind::Picture;
};

// Pictures up to this size, as the file has it, are worth a short wait: they are there before the game's own is ever seen.
constexpr u64 kSmallPicture = 512 * 1024;
constexpr int kPictureWait = 8;                         // milliseconds, in a picture that brings such ones
constexpr size_t kPicturesAtOnce = size_t{16} << 20;    // bytes handed to the graphics card in one picture, or one that is larger
constexpr u64 kUnknownMemory = u64{2} << 30;            // a graphics card's, where it can't be asked

}  // namespace

struct GfxPlayer::Impl {
  explicit Impl(rhi::Device& d) : device(d), meshes(d) {}
  ~Impl();

  rhi::Device& device;
  rhi::ShaderHandle drawVs, drawFs, visibleVs, skinVs, mapsVs, mapsFs, reliefVs, reliefStripVs, reliefFs, postVs, postFs, fogVs, fogFs;
  std::unordered_map<u64, rhi::PipelineHandle> pipelines;
  std::unordered_map<u32, rhi::SamplerHandle> samplers;
  std::vector<GameTexture> textures = std::vector<GameTexture>(SSX_GFX_MAX_TEXTURES);
  std::unique_ptr<PictureLoader> pictures;     // from the first one on
  std::unordered_map<u64, PictureUse> pictureOf;  // asked for and not yet shown
  u64 lastTicket = 0;
  std::vector<rhi::TextureHandle> mips;        // this frame's textures whose smaller levels are to be made
  bool smallPictures = false;                  // some of this frame's
  rhi::TextureHandle white;
  rhi::BufferHandle vertices, indices;
  u64 vertexCapacity = 0, indexCapacity = 0;
  MeshStore meshes;
  rhi::BufferHandle rows;  // the frame's rows, for its skins
  u64 rowCapacity = 0;

  int renderScale = 3;
  float look[4] = {0.0f, 1.0f, 1.0f, 0.0f};  // as game_post.hlsl has it
  i32 frameWidth = 0, frameHeight = 0;     // the module's frame size
  bool depthReversed = false;              // the frame being played's depth_reversed
  u32 targetWidth = 0, targetHeight = 0;   // ours (frame * renderScale)
  rhi::TextureHandle frameColour, frameDepth, frameCopy, picture;
  bool hasPicture = false;
  bool warnedFeedback = false;

  rhi::PipelineHandle Pipeline(const PipelineKey& key);
  rhi::SamplerHandle Sampler(bool clampU, bool clampV, bool linearMin, bool linearMag, bool mipmap);
  void EnsureTargets(i32 width, i32 height);
  void EnsureBuffers(const SsxGfxFrame& frame);
  void ApplyTextureCommands(rhi::CommandList& cl, const SsxGfxFrame& frame);
  void DropTexture(GameTexture& t);
  void DropMaps(GameTexture& t);
  void AskForMaps(i32 id, GameTexture& t, const SsxGfxTextureCommand& c);
  void NeedPictures();
  void AskForPicture(i32 id, GameTexture& t, const SsxGfxTextureCommand& c);
  void ShowPictures();
  rhi::TextureHandle TargetTexture(i32 target) const;
  void BeginTarget(rhi::CommandList& cl, i32 target, rhi::LoadOp load, bool withDepth);
  void ScissorRect(rhi::CommandList& cl, i32 target, const i32 rect[4]);
  void RunDraws(rhi::CommandList& cl, const SsxGfxFrame& frame, const SsxGfxPass& pass);
  // What is bound for the skins of a run of draws.
  struct SkinState {
    const MeshPage* page = nullptr;
    SkinUniforms uniforms{};
    bool pushed = false;  // uniforms are the shader's now
    const MapUniforms* maps = nullptr;  // with the lamps still to be filled in, for a draw whose texture has maps
  };
  void DrawSkin(rhi::CommandList& cl, const SsxGfxFrame& frame, const SsxGfxSkin& skin, SkinState& state);
  void RunClear(rhi::CommandList& cl, const SsxGfxPass& pass);
  void RunGrab(rhi::CommandList& cl, const SsxGfxPass& pass);
  void RunFog(rhi::CommandList& cl, const SsxGfxPass& pass);
  void RunTint(rhi::CommandList& cl, const SsxGfxPass& pass);
  void RunCapture(rhi::CommandList& cl, const SsxGfxPass& pass);
  void Copy(rhi::CommandList& cl, rhi::TextureHandle source, rhi::Format format, const float scale[4], const float add[3],
            bool linear, bool looks = false);
  void Fill(rhi::CommandList& cl, rhi::Format format, const float colour[4]);
  // The frame's colour into frameCopy (outside a render pass).
  void CopyFrameAside(rhi::CommandList& cl);
};

GfxPlayer::Impl::~Impl() {
  for (auto& [key, p] : pipelines) device.DestroyPipeline(p);
  for (auto& [key, s] : samplers) device.DestroySampler(s);
  for (GameTexture& t : textures) {
    if (t.handle) device.DestroyTexture(t.handle);
  }
  for (rhi::TextureHandle t : {white, frameColour, frameDepth, frameCopy, picture}) {
    if (t) device.DestroyTexture(t);
  }
  if (vertices) device.DestroyBuffer(vertices);
  if (indices) device.DestroyBuffer(indices);
  if (rows) device.DestroyBuffer(rows);
  for (rhi::ShaderHandle s : {drawVs, drawFs, visibleVs, skinVs, mapsVs, mapsFs, reliefVs, reliefStripVs, reliefFs, postVs, postFs, fogVs, fogFs}) {
    if (s) device.DestroyShader(s);
  }
}

rhi::PipelineHandle GfxPlayer::Impl::Pipeline(const PipelineKey& key) {
  const u64 packed = key.Pack();
  auto it = pipelines.find(packed);
  if (it != pipelines.end()) return it->second;
  rhi::GraphicsPipelineDesc desc;
  desc.primitive = key.lines ? rhi::PrimitiveType::LineList : rhi::PrimitiveType::TriangleList;
  desc.blend = key.blend ? rhi::BlendMode::Custom : rhi::BlendMode::Opaque;
  desc.blendState = key.blendState;
  desc.depth = key.depth;
  desc.colorFormat = key.colour;
  desc.depthFormat = key.depthFormat;
  switch (key.program) {
    case Program::Draw:
    case Program::DrawVisible:
    case Program::DrawRelief:
      desc.vertexShader = key.program == Program::DrawVisible ? visibleVs : key.program == Program::DrawRelief ? reliefStripVs : drawVs;
      desc.fragmentShader = key.program == Program::DrawRelief ? reliefFs : drawFs;
      desc.vertexStride = sizeof(SsxGfxVertex);
      desc.vertexAttributes = {
          {0, rhi::VertexFormat::Float4, offsetof(SsxGfxVertex, x)},
          {1, rhi::VertexFormat::Float2, offsetof(SsxGfxVertex, u)},
          {2, rhi::VertexFormat::Float4, offsetof(SsxGfxVertex, r)},
          {3, rhi::VertexFormat::Float2, offsetof(SsxGfxVertex, u1)},
      };
      desc.debugName = "game draw";
      break;
    case Program::DrawSkin:
    case Program::DrawMaps:
    case Program::DrawSkinRelief:
      desc.vertexShader = key.program == Program::DrawMaps ? mapsVs : key.program == Program::DrawSkinRelief ? reliefVs : skinVs;
      desc.fragmentShader = key.program == Program::DrawMaps ? mapsFs : key.program == Program::DrawSkinRelief ? reliefFs : drawFs;
      desc.vertexStride = sizeof(SsxGfxMeshVertex);
      desc.vertexAttributes = {
          {0, rhi::VertexFormat::Float4, offsetof(SsxGfxMeshVertex, x)},
          {1, rhi::VertexFormat::Float4, offsetof(SsxGfxMeshVertex, nx)},
          {2, rhi::VertexFormat::Float2, offsetof(SsxGfxMeshVertex, u)},
          {3, rhi::VertexFormat::Float2, offsetof(SsxGfxMeshVertex, u1)},
      };
      desc.debugName = "game skin";
      break;
    case Program::Post:
      desc.vertexShader = postVs;
      desc.fragmentShader = postFs;
      desc.debugName = "game post";
      break;
    case Program::Fog:
      desc.vertexShader = fogVs;
      desc.fragmentShader = fogFs;
      desc.debugName = "game fog";
      break;
  }
  const rhi::PipelineHandle p = device.CreateGraphicsPipeline(desc);
  pipelines.emplace(packed, p);
  return p;
}

rhi::SamplerHandle GfxPlayer::Impl::Sampler(bool clampU, bool clampV, bool linearMin, bool linearMag, bool mipmap) {
  const u32 key = (clampU ? 1u : 0u) | (clampV ? 2u : 0u) | (linearMin ? 4u : 0u) | (linearMag ? 8u : 0u) | (mipmap ? 16u : 0u);
  auto it = samplers.find(key);
  if (it != samplers.end()) return it->second;
  rhi::SamplerDesc desc;
  desc.minFilter = linearMin ? rhi::Filter::Linear : rhi::Filter::Nearest;
  desc.magFilter = linearMag ? rhi::Filter::Linear : rhi::Filter::Nearest;
  desc.mipmapMode = mipmap ? rhi::MipmapMode::Linear : rhi::MipmapMode::None;
  desc.addressModeU = clampU ? rhi::AddressMode::ClampToEdge : rhi::AddressMode::Repeat;
  desc.addressModeV = clampV ? rhi::AddressMode::ClampToEdge : rhi::AddressMode::Repeat;
  desc.sharpAtAnAngle = true;
  desc.debugName = "game sampler";
  const rhi::SamplerHandle s = device.CreateSampler(desc);
  samplers.emplace(key, s);
  return s;
}

void GfxPlayer::Impl::EnsureTargets(i32 width, i32 height) {
  const u32 w = static_cast<u32>(std::max(width, 1) * renderScale);
  const u32 h = static_cast<u32>(std::max(height, 1) * renderScale);
  frameWidth = width;
  frameHeight = height;
  if (frameColour && w == targetWidth && h == targetHeight) return;
  for (rhi::TextureHandle* t : {&frameColour, &frameDepth, &frameCopy, &picture}) {
    if (*t) device.DestroyTexture(*t);
  }
  const rhi::TextureUsage colour = rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget;
  frameColour = device.CreateTexture({.width = w, .height = h, .format = kColourFormat, .usage = colour, .debugName = "game frame"});
  frameDepth = device.CreateTexture({.width = w,
                                     .height = h,
                                     .format = kDepthFormat,
                                     .usage = rhi::TextureUsage::Sampled | rhi::TextureUsage::DepthTarget,
                                     .debugName = "game depth"});
  frameCopy = device.CreateTexture({.width = w, .height = h, .format = kColourFormat, .usage = colour, .debugName = "game frame copy"});
  picture = device.CreateTexture({.width = w, .height = h, .format = kColourFormat, .usage = colour, .debugName = "game picture"});
  targetWidth = w;
  targetHeight = h;
  hasPicture = false;
}

void GfxPlayer::Impl::EnsureBuffers(const SsxGfxFrame& frame) {
  const u64 vbytes = static_cast<u64>(frame.vertex_count) * sizeof(SsxGfxVertex);
  const u64 ibytes = static_cast<u64>(frame.index_count) * sizeof(u32);
  if (vbytes > vertexCapacity) {
    if (vertices) device.DestroyBuffer(vertices);
    vertexCapacity = std::max<u64>(vbytes, vertexCapacity * 2);
    vertices = device.CreateBuffer({.size = vertexCapacity, .usage = rhi::BufferUsage::Vertex, .debugName = "game vertices"});
  }
  if (ibytes > indexCapacity) {
    if (indices) device.DestroyBuffer(indices);
    indexCapacity = std::max<u64>(ibytes, indexCapacity * 2);
    indices = device.CreateBuffer({.size = indexCapacity, .usage = rhi::BufferUsage::Index, .debugName = "game indices"});
  }
  const u64 rbytes = static_cast<u64>(frame.row_count) * sizeof(Row);
  if (rbytes > rowCapacity) {
    if (rows) device.DestroyBuffer(rows);
    rowCapacity = std::max<u64>(rbytes, rowCapacity * 2);
    rows = device.CreateBuffer({.size = rowCapacity, .usage = rhi::BufferUsage::Storage, .debugName = "game skin rows"});
  }
}

// One mesh of a draw, whose state is set.
void GfxPlayer::Impl::DrawSkin(rhi::CommandList& cl, const SsxGfxFrame& frame, const SsxGfxSkin& skin, SkinState& state) {
  const Mesh* mesh = meshes.Get(skin.mesh);
  const auto inside = [&](u32 first, u64 count) { return first + count <= frame.row_count; };
  if (!mesh || skin.bone_count == 0 || !inside(skin.bones, u64{skin.bone_count} * 7)) return;
  if (skin.light != SSX_GFX_NO_ROWS && !inside(skin.light, 10)) return;
  if (skin.sphere != SSX_GFX_NO_ROWS && !inside(skin.sphere, 2)) return;
  if (skin.lamp_count > 0 && !inside(skin.lamps, u64{skin.lamp_count} * 2 + 1)) return;
  SkinUniforms u{};
  u.bones = skin.bones;
  u.boneCount = skin.bone_count;
  u.light = skin.light;
  u.sphere = skin.sphere;
  u.lamps = skin.lamps;
  u.lampCount = skin.lamp_count;
  u.vertexColours = skin.vertex_colours;
  std::memcpy(u.uvOffset, skin.uv_offset, sizeof(u.uvOffset));
  if (skin.morphs != SSX_GFX_NO_ROWS && inside(skin.morphs, (u64{mesh->morphCount} + 3) / 4)) {
    u.weights = skin.morphs;
    u.morphs = mesh->firstMorph;
    u.morphCount = mesh->morphCount;
  }
  if (skin.blended && mesh->morphCount > 0) {
    u.blended = 1;
    u.morphs = mesh->firstMorph;
    u.morphCount = mesh->morphCount;
  }
  std::memcpy(u.colour, skin.colour, sizeof(u.colour));
  std::memcpy(u.origin, skin.origin, sizeof(u.origin));
  if (state.maps) {
    u.eye = skin.eye;
    MapUniforms m = *state.maps;
    m.lamps = static_cast<i32>(skin.lamp_count);
    std::memcpy(m.rows, frame.rows + size_t{skin.lamps} * 4, (size_t{skin.lamp_count} * 2 + 1) * sizeof(m.rows[0]));
    const auto brightness = [&](i32 lamp) { return m.rows[2 + lamp * 2][0] + m.rows[2 + lamp * 2][1] + m.rows[2 + lamp * 2][2]; };
    m.strongest = 0;
    for (i32 l = 1; l < m.lamps; ++l) m.strongest = brightness(l) > brightness(m.strongest) ? l : m.strongest;
    cl.PushFragmentUniforms(1, &m, sizeof(m));
  }
  if (state.page != mesh->page) {
    state.page = mesh->page;
    cl.SetVertexBuffer(mesh->page->vertices.buffer, 0);
    cl.SetIndexBuffer(mesh->page->indices.buffer, 0, rhi::IndexType::U32);
  }
  // A course's surface is thousands of pieces that all lie where they are, with the same uniforms.
  if (!state.pushed || std::memcmp(&u, &state.uniforms, sizeof(u)) != 0) {
    cl.PushVertexUniforms(0, &u, sizeof(u));
    state.uniforms = u;
    state.pushed = true;
  }
  cl.DrawIndexed(mesh->indexCount, mesh->firstIndex, static_cast<i32>(mesh->firstVertex));
}

void GfxPlayer::Impl::DropMaps(GameTexture& t) {
  for (GameTexture::Map* map : {&t.bump, &t.gloss}) {
    if (map->handle) {
      std::erase(mips, map->handle);
      device.DestroyTexture(map->handle);
    }
    if (map->ticket != 0) {
      pictures->Forget(map->ticket, map->memory);
      pictureOf.erase(map->ticket);
    }
    *map = {};
  }
  t.maps.clear();
}

void GfxPlayer::Impl::DropTexture(GameTexture& t) {
  DropMaps(t);
  if (t.handle) {
    std::erase(mips, t.handle);
    device.DestroyTexture(t.handle);
  }
  if (t.ticket != 0) {
    pictures->Forget(t.ticket, t.pictureMemory);
    pictureOf.erase(t.ticket);
  }
  t = {};
}

// What a command has the host show in place of its pixels, to tell it from another: empty for nothing.
std::string Wanted(const SsxGfxTextureCommand& c) {
  std::string wanted = c.picture ? c.picture : "";
  if (c.picture && c.picture_brightness > 0) wanted += std::format("\n{}", c.picture_brightness);
  for (u32 i = 0; i < c.layer_count; ++i) wanted += std::format("\n{}{}", c.layers[i].whole ? '=' : '+', c.layers[i].picture);
  if (!c.picture && c.layer_count > 0) wanted += std::format("\n{:x}", std::hash<std::string_view>{}({reinterpret_cast<const char*>(c.pixels), static_cast<size_t>(c.width) * static_cast<size_t>(c.height) * 4}));
  return wanted;
}

void GfxPlayer::Impl::NeedPictures() {
  if (pictures) return;
  // Half of the graphics memory: the rest is the screen's, the course's and other programs'.
  const u64 memory = platform::GraphicsMemory(device.GetAdapterName());
  pictures = std::make_unique<PictureLoader>((memory > 0 ? memory : kUnknownMemory) / 2, device.SupportsFormat(rhi::Format::BC7_Unorm));
  log::Info("Mods: their pictures can take {} MB of the graphics memory{}", (memory > 0 ? memory : kUnknownMemory) >> 21, memory > 0 ? "" : ", whose size isn't known");
}

// The maps that a command brings, unless the texture has them or brought none. The pixels may change under them.
void GfxPlayer::Impl::AskForMaps(i32 id, GameTexture& t, const SsxGfxTextureCommand& c) {
  const std::string bump = c.bump ? c.bump : "", gloss = c.gloss ? c.gloss : "";
  const std::string maps = bump.empty() && gloss.empty() ? "" : bump + "\n" + gloss;
  if (t.maps == maps) return;
  DropMaps(t);
  t.maps = maps;
  if (maps.empty()) return;
  NeedPictures();
  const auto ask = [&](const std::string& path, GameTexture::Map& map, PictureUse::Kind kind) {
    if (path.empty()) return;
    map.ticket = ++lastTicket;
    pictureOf[map.ticket] = {id, kind};
    pictures->Ask({map.ticket, path, c.picture_across, c.picture_down, 1.0f, static_cast<u32>(std::max(c.width, c.height))});
  };
  ask(bump, t.bump, PictureUse::Kind::Bump);
  ask(gloss, t.gloss, PictureUse::Kind::Gloss);
}

void GfxPlayer::Impl::AskForPicture(i32 id, GameTexture& t, const SsxGfxTextureCommand& c) {
  NeedPictures();
  t.ticket = ++lastTicket;
  t.picture = Wanted(c);
  t.across = c.picture_across;
  t.down = c.picture_down;
  pictureOf[t.ticket] = {id, PictureUse::Kind::Picture};
  PictureRequest request{t.ticket, c.picture ? c.picture : "", t.across, t.down, c.picture_alpha, static_cast<u32>(std::max(c.width, c.height))};
  // With layers over it the two are made one here, at the game's brightness.
  const float brightness = c.picture && c.picture_brightness > 0 ? c.picture_brightness : 1.0f;
  (c.layer_count > 0 ? request.brightness : t.brightness) = brightness;
  for (u32 i = 0; i < c.layer_count; ++i) request.layers.push_back({c.layers[i].picture, c.layers[i].whole != 0});
  if (!c.picture) {
    const auto part = [](i32 of, float share) { return std::clamp(static_cast<u32>(std::lround(static_cast<float>(of) * share)), 1u, static_cast<u32>(of)); };
    const size_t bytes = static_cast<size_t>(c.width) * static_cast<size_t>(c.height) * 4;
    request.own = Crop({static_cast<u32>(c.width), static_cast<u32>(c.height), {c.pixels, c.pixels + bytes}}, 0, 0, part(c.width, t.across), part(c.height, t.down));
  }
  const std::string first = c.picture ? c.picture : c.layers[0].picture;
  pictures->Ask(std::move(request));
  if (const u64 size = platform::PartReader::SizeOf(first); size > 0 && size <= kSmallPicture) smallPictures = true;
}

// Puts what has been read by now in place of the games' own.
void GfxPlayer::Impl::ShowPictures() {
  if (smallPictures) pictures->Wait(kPictureWait);
  smallPictures = false;
  size_t shown = 0;
  LoadedPicture p;
  while (shown < kPicturesAtOnce && pictures->Take(p)) {
    const auto wanted = pictureOf.find(p.ticket);
    if (wanted == pictureOf.end()) {  // its texture went while it was on its way
      if (!p.pixels.empty()) pictures->Forget(p.ticket, p.Memory());
      continue;
    }
    const PictureUse use = wanted->second;
    GameTexture& t = textures[static_cast<size_t>(use.texture)];
    GameTexture::Map* const map = use.kind == PictureUse::Kind::Bump ? &t.bump : use.kind == PictureUse::Kind::Gloss ? &t.gloss : nullptr;
    pictureOf.erase(wanted);
    if (p.pixels.empty()) continue;
    const bool packed = p.packedLevels > 0, draw = (t.mipmaps || map) && !packed;  // whose smaller levels are still to be made
    const rhi::TextureHandle handle = device.CreateTexture({.width = p.width,
                                                            .height = p.height,
                                                            .format = packed ? rhi::Format::BC7_Unorm : kColourFormat,
                                                            .usage = draw ? rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget : rhi::TextureUsage::Sampled,
                                                            .mipLevels = packed ? p.packedLevels : draw ? Levels(static_cast<i32>(p.width), static_cast<i32>(p.height)) : 1,
                                                            .debugName = "mod picture"});
    if (!handle) {  // no memory left after all: the game's own stays
      pictures->Forget(p.ticket, p.Memory());
      (map ? map->ticket : t.ticket) = 0;
      continue;
    }
    size_t from = 0;
    for (u32 level = 0; level < std::max(p.packedLevels, 1u); ++level) {
      const u32 w = p.width >> level, h = p.height >> level;
      const size_t bytes = size_t{w} * h * (packed ? 1 : 4);
      device.UpdateTexture(handle, {0, 0, w, h, level}, p.pixels.data() + from, bytes);
      from += bytes;
    }
    if (map) {
      map->handle = handle;
      map->memory = p.Memory();
    } else {
      std::erase(mips, t.handle);
      device.DestroyTexture(t.handle);
      t.handle = handle;
      t.pictureMemory = p.Memory();
    }
    if (draw) mips.push_back(handle);
    shown += p.pixels.size();
  }
}

void GfxPlayer::Impl::ApplyTextureCommands(rhi::CommandList& cl, const SsxGfxFrame& frame) {
  std::vector<rhi::TextureHandle> clears;
  mips.clear();
  for (u32 i = 0; i < frame.texture_count; ++i) {
    const SsxGfxTextureCommand& c = frame.textures[i];
    if (c.id < 0 || c.id >= SSX_GFX_MAX_TEXTURES) continue;
    GameTexture& t = textures[static_cast<size_t>(c.id)];
    switch (c.op) {
      case SSX_GFX_TEXTURE_CREATE: {
        DropTexture(t);
        if (c.width <= 0 || c.height <= 0) break;
        const u32 levels = c.mipmaps ? Levels(c.width, c.height) : 1;
        rhi::TextureUsage usage = rhi::TextureUsage::Sampled;
        if (c.render_target || levels > 1) usage = usage | rhi::TextureUsage::ColorTarget;
        // Textures drawn into (shadows, screen grabs) get the frame's extra resolution too; they are only ever
        // sampled by normalised coordinates, so the module never sees the difference.
        const i32 scale = c.render_target ? renderScale : 1;
        t.handle = device.CreateTexture({.width = static_cast<u32>(c.width * scale),
                                         .height = static_cast<u32>(c.height * scale),
                                         .format = kColourFormat,
                                         .usage = usage,
                                         .mipLevels = levels,
                                         .debugName = "game texture"});
        t.width = c.width;
        t.height = c.height;
        t.renderTarget = c.render_target != 0;
        t.scale = scale;
        t.mipmaps = levels > 1;
        if (t.renderTarget) clears.push_back(t.handle);
        break;
      }
      case SSX_GFX_TEXTURE_UPLOAD:
        if (t.handle && t.scale == 1 && c.pixels && c.width == t.width && c.height == t.height) {
          const bool shown = c.picture || c.layer_count > 0;
          if (shown && t.ticket != 0 && t.picture == Wanted(c) && t.across == c.picture_across && t.down == c.picture_down) {  // it has it
            AskForMaps(c.id, t, c);
            break;
          }
          if (t.ticket != 0) {
            const GameTexture before = t;
            DropTexture(t);
            t.handle = device.CreateTexture({.width = static_cast<u32>(before.width),
                                             .height = static_cast<u32>(before.height),
                                             .format = kColourFormat,
                                             .usage = before.mipmaps ? rhi::TextureUsage::Sampled | rhi::TextureUsage::ColorTarget : rhi::TextureUsage::Sampled,
                                             .mipLevels = before.mipmaps ? Levels(before.width, before.height) : 1,
                                             .debugName = "game texture"});
            t.width = before.width;
            t.height = before.height;
            t.mipmaps = before.mipmaps;
          }
          const size_t bytes = static_cast<size_t>(c.width) * static_cast<size_t>(c.height) * 4;
          device.UpdateTexture(t.handle, {0, 0, static_cast<u32>(c.width), static_cast<u32>(c.height)}, c.pixels, bytes);
          if (t.mipmaps) mips.push_back(t.handle);
          if (shown) AskForPicture(c.id, t, c);
          AskForMaps(c.id, t, c);
        }
        break;
      case SSX_GFX_TEXTURE_DESTROY:
        DropTexture(t);
        break;
      default: break;
    }
  }
  if (pictures) ShowPictures();
  for (rhi::TextureHandle h : mips) cl.GenerateMipmaps(h);
  // New render targets start out clear.
  for (rhi::TextureHandle h : clears) {
    rhi::RenderPassDesc pass;
    pass.color = h;
    pass.colorLoad = rhi::LoadOp::Clear;
    pass.clear = {0.0f, 0.0f, 0.0f, 0.0f};
    cl.BeginRendering(pass);
    cl.EndRendering();
  }
}

rhi::TextureHandle GfxPlayer::Impl::TargetTexture(i32 target) const {
  if (target < 0) return frameColour;
  if (target >= SSX_GFX_MAX_TEXTURES) return {};
  const GameTexture& t = textures[static_cast<size_t>(target)];
  return t.renderTarget ? t.handle : rhi::TextureHandle{};
}

void GfxPlayer::Impl::BeginTarget(rhi::CommandList& cl, i32 target, rhi::LoadOp load, bool withDepth) {
  rhi::RenderPassDesc pass;
  pass.color = TargetTexture(target);
  pass.colorLoad = load;
  if (withDepth && target < 0) {
    pass.depth = frameDepth;
    pass.depthLoad = rhi::LoadOp::Load;
  }
  cl.BeginRendering(pass);
}

// A rectangle in the target's own pixels as a scissor on our texture (the frame is renderScale times larger).
void GfxPlayer::Impl::ScissorRect(rhi::CommandList& cl, i32 target, const i32 rect[4]) {
  i32 tw, th, scale;
  if (target < 0) {
    tw = static_cast<i32>(targetWidth);
    th = static_cast<i32>(targetHeight);
    scale = renderScale;
  } else {
    const GameTexture& t = textures[static_cast<size_t>(target)];
    tw = t.width * t.scale;
    th = t.height * t.scale;
    scale = t.scale;
  }
  if (rect[2] <= 0 || rect[3] <= 0) {
    cl.SetScissor(0, 0, static_cast<u32>(tw), static_cast<u32>(th));
    return;
  }
  const i32 x0 = std::clamp(rect[0] * scale, 0, tw);
  const i32 y0 = std::clamp(rect[1] * scale, 0, th);
  const i32 x1 = std::clamp((rect[0] + rect[2]) * scale, 0, tw);
  const i32 y1 = std::clamp((rect[1] + rect[3]) * scale, 0, th);
  cl.SetScissor(x0, y0, static_cast<u32>(std::max(x1 - x0, 0)), static_cast<u32>(std::max(y1 - y0, 0)));
}

void GfxPlayer::Impl::RunDraws(rhi::CommandList& cl, const SsxGfxFrame& frame, const SsxGfxPass& pass) {
  const rhi::TextureHandle target = TargetTexture(pass.target);
  if (!target) return;
  const bool toFrame = pass.target < 0;
  rhi::PipelineHandle bound;
  bool withDepth = true;
  bool skins = false;  // the meshes' buffers are bound, not the frame's
  SkinState skinState;
  auto buffers = [&] {
    if (skins) {
      skinState = {};  // a page's buffers and the uniforms come with its first mesh
      const rhi::BufferHandle storage[2] = {rows, meshes.Morphs()};
      cl.SetVertexStorageBuffers(0, storage, 2);
    } else if (vertices && indices) {
      cl.SetVertexBuffer(vertices, 0);
      cl.SetIndexBuffer(indices, 0, rhi::IndexType::U32);
    }
  };
  auto begin = [&] {
    BeginTarget(cl, pass.target, rhi::LoadOp::Load, withDepth);
    buffers();
    bound = rhi::PipelineHandle{};
  };
  begin();
  for (u32 i = pass.first; i < pass.first + pass.count && i < frame.draw_count; ++i) {
    const SsxGfxDraw& d = frame.draws[i];
    const bool skinned = d.skin_count > 0;
    if (skinned) {
      if (u64{d.first_skin} + d.skin_count > frame.skin_count || !rows || !meshes.Morphs()) continue;
    } else if (d.index_count == 0 || u64{d.first_index} + d.index_count > frame.index_count) {
      continue;
    }
    if (d.scissor[2] <= 0 && d.scissor[0] < 0) continue;  // an empty scissor
    // A target is never sampled while it is drawn into.
    if ((d.texture0 >= 0 && d.texture0 == pass.target) || (d.lightmap && d.texture1 == pass.target)) {
      if (!warnedFeedback) {
        warnedFeedback = true;
        log::Warn("Game draw samples the texture it draws into; left out");
      }
      continue;
    }
    // A draw that fades by what the frame's depth leaves in view reads the depth, so it is left off the pass.
    const bool visible = toFrame && !skinned && d.visible_rect[2] > 0.0f;
    if (toFrame && visible == withDepth) {
      withDepth = !visible;
      cl.EndRendering();
      begin();
    }
    const bool destAlpha = toFrame && d.dest_alpha_test != 0;
    if (destAlpha) {
      // The destination alpha test reads the frame as it is now: copied aside (outside the pass), then the pass
      // goes on.
      cl.EndRendering();
      CopyFrameAside(cl);
      begin();
    }
    if (skinned != skins) {
      skins = skinned;
      buffers();
    }
    const GameTexture* t0 = d.texture0 >= 0 && d.texture0 < SSX_GFX_MAX_TEXTURES ? &textures[static_cast<size_t>(d.texture0)] : nullptr;
    // Maps show on meshes that are lit by lamps.
    bool maps = skinned && t0 && t0->handle && t0->HasMaps();
    for (u32 k = 0; maps && k < d.skin_count; ++k) {
      const SsxGfxSkin& s = frame.skins[d.first_skin + k];
      maps = s.has_eye != 0 && u64{s.eye} + 3 <= frame.row_count && s.lamp_count > 0 && s.lamp_count <= kMapLamps && u64{s.lamps} + s.lamp_count * 2 + 1 <= frame.row_count && s.sphere == SSX_GFX_NO_ROWS;
    }
    // And on surfaces whose light is done already, where the game says from where the sun shines.
    const bool relief = !maps && !visible && !d.lines && d.has_relief && t0 && t0->handle && t0->bump.handle && u64{d.relief} + 4 <= frame.row_count;
    PipelineKey key;
    key.program = relief ? (skinned ? Program::DrawSkinRelief : Program::DrawRelief) : maps ? Program::DrawMaps : skinned ? Program::DrawSkin : visible ? Program::DrawVisible : Program::Draw;
    key.lines = !skinned && d.lines != 0;
    key.blend = d.blend != 0;
    if (key.blend) {
      key.blendState = {ToRhiOp(d.blend_op), ToRhi(d.blend_src), ToRhi(d.blend_dst),
                        ToRhiOp(d.alpha_op), ToRhi(d.alpha_src), ToRhi(d.alpha_dst)};
    }
    if (toFrame && withDepth) {
      key.depthFormat = kDepthFormat;
      // A draw that always passes but writes its depth (the hole SSX 3 cuts for a board's trail) needs the test on: a GPU
      // writes no depth without it.
      key.depth.test = d.depth_test != SSX_GFX_COMPARE_ALWAYS || d.depth_write != 0;
      key.depth.compare = ToRhiCompare(d.depth_test);
      key.depth.write = d.depth_write != 0;
    }
    const rhi::PipelineHandle p = Pipeline(key);
    if (!p) continue;
    if (!(p == bound)) {
      cl.SetPipeline(p);
      bound = p;
    }
    if (key.blend && (UsesConstant(d.blend_src) || UsesConstant(d.blend_dst) || UsesConstant(d.alpha_src) ||
                      UsesConstant(d.alpha_dst))) {
      cl.SetBlendConstant(d.blend_constant, d.blend_constant, d.blend_constant, d.blend_constant);
    }
    rhi::TextureSamplerBinding bindings[5] = {{white, Sampler(true, true, false, false, false)},
                                              {white, Sampler(true, true, false, false, false)},
                                              {destAlpha ? frameCopy : white, Sampler(true, true, false, false, false)},
                                              {white, Sampler(true, true, false, false, false)},
                                              {white, Sampler(true, true, false, false, false)}};
    const bool textured = t0 && t0->handle;
    if (textured) {
      bindings[0] = {t0->handle, Sampler(d.wrap_u == SSX_GFX_WRAP_CLAMP, d.wrap_v == SSX_GFX_WRAP_CLAMP, d.linear_min != 0,
                                         d.linear_mag != 0, d.mipmap != 0 && t0->mipmaps)};
    }
    const GameTexture* t1 = d.lightmap && d.texture1 >= 0 && d.texture1 < SSX_GFX_MAX_TEXTURES ? &textures[static_cast<size_t>(d.texture1)] : nullptr;
    const bool lightmap = t1 && t1->handle;
    if (lightmap) {
      bindings[1] = {t1->handle, Sampler(true, true, d.linear_min1 != 0, d.linear_mag1 != 0, d.mipmap1 != 0 && t1->mipmaps)};
    }
    MapUniforms mapUniforms{};
    skinState.maps = maps ? &mapUniforms : nullptr;
    if (maps) {
      const rhi::SamplerHandle sampler = Sampler(d.wrap_u == SSX_GFX_WRAP_CLAMP, d.wrap_v == SSX_GFX_WRAP_CLAMP, true, true, true);
      mapUniforms.bump = t0->bump.handle ? 1 : 0;
      mapUniforms.gloss = t0->gloss.handle ? 1 : 0;
      if (t0->bump.handle) bindings[3] = {t0->bump.handle, sampler};
      if (t0->gloss.handle) bindings[4] = {t0->gloss.handle, sampler};
    }
    if (relief) {
      bindings[3] = {t0->bump.handle, Sampler(d.wrap_u == SSX_GFX_WRAP_CLAMP, d.wrap_v == SSX_GFX_WRAP_CLAMP, true, true, true)};
      cl.PushFragmentUniforms(1, frame.rows + size_t{d.relief} * 4, 16 * sizeof(float));
    }
    cl.SetFragmentSamplers(0, bindings, maps ? 5 : relief ? 4 : 3);
    DrawUniforms u{};
    u.textured = textured ? 1 : 0;
    u.combine = d.combine;
    u.textureAlpha = d.texture_alpha;
    u.lightmap = lightmap ? 1 : 0;
    u.alphaTest = d.alpha_test;
    u.alphaRef = d.alpha_ref;
    u.colourScale = d.colour_scale;
    u.alphaScale = d.alpha_scale;
    u.rgbFromAlpha = d.rgb_from_alpha;
    u.destAlphaTest = destAlpha ? d.dest_alpha_test : 0;
    u.textureScale = textured && t0->pictureMemory > 0 ? t0->brightness : 1.0f;
    cl.PushFragmentUniforms(0, &u, sizeof(u));
    if (visible) {
      const rhi::TextureSamplerBinding depth{frameDepth, Sampler(true, true, false, false, false)};
      cl.SetVertexSamplers(0, &depth, 1);
      VisibleUniforms v{};
      std::memcpy(v.rect, d.visible_rect, sizeof(v.rect));
      const bool clipped = d.scissor[2] > 0 && d.scissor[3] > 0;
      v.bounds[0] = static_cast<float>(clipped ? std::max(d.scissor[0], 0) : 0);
      v.bounds[1] = static_cast<float>(clipped ? std::max(d.scissor[1], 0) : 0);
      v.bounds[2] = static_cast<float>(clipped ? std::min(d.scissor[0] + d.scissor[2], frameWidth) : frameWidth);
      v.bounds[3] = static_cast<float>(clipped ? std::min(d.scissor[1] + d.scissor[3], frameHeight) : frameHeight);
      v.depth = d.visible_depth;
      v.scale = static_cast<float>(renderScale);
      v.reversed = depthReversed ? 1.0f : 0.0f;
      v.shrinks = d.visible_shrinks != 0 ? 1.0f : 0.0f;
      std::memcpy(v.centre, d.visible_centre, sizeof(v.centre));
      v.none = d.visible_none;
      v.full = d.visible_full > d.visible_none ? d.visible_full : 0.0f;
      cl.PushVertexUniforms(0, &v, sizeof(v));
    }
    ScissorRect(cl, pass.target, d.scissor);
    if (skinned) {
      for (u32 k = 0; k < d.skin_count; ++k) DrawSkin(cl, frame, frame.skins[d.first_skin + k], skinState);
    } else {
      cl.DrawIndexed(d.index_count, d.first_index, 0);
    }
  }
  cl.EndRendering();
}

void GfxPlayer::Impl::Fill(rhi::CommandList& cl, rhi::Format format, const float colour[4]) {
  PipelineKey key;
  key.program = Program::Post;
  key.colour = format;
  cl.SetPipeline(Pipeline(key));
  const rhi::TextureSamplerBinding binding{white, Sampler(true, true, false, false, false)};
  cl.SetFragmentSamplers(0, &binding, 1);
  PostUniforms u{};
  std::memcpy(u.fill, colour, sizeof(u.fill));
  u.mode = 1;
  cl.PushFragmentUniforms(0, &u, sizeof(u));
  cl.Draw(3, 0);
}

void GfxPlayer::Impl::Copy(rhi::CommandList& cl, rhi::TextureHandle source, rhi::Format format, const float scale[4],
                           const float add[3], bool linear, bool looks) {
  PipelineKey key;
  key.program = Program::Post;
  key.colour = format;
  cl.SetPipeline(Pipeline(key));
  const rhi::TextureSamplerBinding binding{source, Sampler(true, true, linear, linear, false)};
  cl.SetFragmentSamplers(0, &binding, 1);
  PostUniforms u{};
  std::memcpy(u.scale, scale, sizeof(u.scale));
  if (add) std::memcpy(u.add, add, 3 * sizeof(float));
  u.mode = looks ? 4 : 0;
  if (looks) std::memcpy(u.look, look, sizeof(u.look));
  cl.PushFragmentUniforms(0, &u, sizeof(u));
  cl.Draw(3, 0);
}

void GfxPlayer::Impl::RunClear(rhi::CommandList& cl, const SsxGfxPass& pass) {
  const rhi::TextureHandle target = TargetTexture(pass.target);
  if (!target) return;
  if (pass.rect[2] <= 0 || pass.rect[3] <= 0) {
    rhi::RenderPassDesc rp;
    rp.color = target;
    rp.colorLoad = rhi::LoadOp::Clear;
    rp.clear = {pass.colour[0], pass.colour[1], pass.colour[2], pass.colour[3]};
    if (pass.target < 0) {
      rp.depth = frameDepth;
      rp.depthLoad = rhi::LoadOp::Clear;
      rp.clearDepth = depthReversed ? 0.0f : 1.0f;
    }
    cl.BeginRendering(rp);
    cl.EndRendering();
    return;
  }
  BeginTarget(cl, pass.target, rhi::LoadOp::Load, false);
  ScissorRect(cl, pass.target, pass.rect);
  Fill(cl, kColourFormat, pass.colour);
  cl.EndRendering();
}

void GfxPlayer::Impl::RunGrab(rhi::CommandList& cl, const SsxGfxPass& pass) {
  const rhi::TextureHandle target = TargetTexture(pass.target);
  if (!target || pass.target < 0) return;
  BeginTarget(cl, pass.target, rhi::LoadOp::Load, false);
  if (hasPicture) {
    const float scale[4] = {1.0f, 1.0f, 1.0f, pass.colour[3]};
    if (pass.rect[2] > 0 && pass.rect[3] > 0 && frameWidth > 0 && frameHeight > 0) {
      // Part of the picture: the viewport is the whole picture at the scale that puts rect over the target.
      const GameTexture& t = textures[static_cast<size_t>(pass.target)];
      const float sx = static_cast<float>(t.width * t.scale) / static_cast<float>(pass.rect[2]);
      const float sy = static_cast<float>(t.height * t.scale) / static_cast<float>(pass.rect[3]);
      cl.SetViewport(-pass.rect[0] * sx, -pass.rect[1] * sy, frameWidth * sx, frameHeight * sy);
    }
    Copy(cl, picture, kColourFormat, scale, nullptr, true);
  } else {
    const float black[4] = {0.0f, 0.0f, 0.0f, pass.colour[3]};
    Fill(cl, kColourFormat, black);
  }
  cl.EndRendering();
}

void GfxPlayer::Impl::RunCapture(rhi::CommandList& cl, const SsxGfxPass& pass) {
  const rhi::TextureHandle target = TargetTexture(pass.target);
  if (!target || pass.target < 0) return;
  BeginTarget(cl, pass.target, rhi::LoadOp::Load, false);
  PipelineKey key;
  key.program = Program::Post;
  key.colour = kColourFormat;
  cl.SetPipeline(Pipeline(key));
  const rhi::TextureSamplerBinding binding{frameColour, Sampler(true, true, true, true, false)};
  cl.SetFragmentSamplers(0, &binding, 1);
  PostUniforms u{};
  std::memcpy(u.scale, pass.colour, sizeof(u.scale));
  // Part of the frame (rect, in frame pixels) as a uv rectangle over the whole target.
  u.mode = 3;
  u.fill[0] = 0.0f;
  u.fill[1] = 0.0f;
  u.fill[2] = 1.0f;
  u.fill[3] = 1.0f;
  if (pass.rect[2] > 0 && pass.rect[3] > 0 && frameWidth > 0 && frameHeight > 0) {
    u.fill[0] = static_cast<float>(pass.rect[0]) / static_cast<float>(frameWidth);
    u.fill[1] = static_cast<float>(pass.rect[1]) / static_cast<float>(frameHeight);
    u.fill[2] = static_cast<float>(pass.rect[2]) / static_cast<float>(frameWidth);
    u.fill[3] = static_cast<float>(pass.rect[3]) / static_cast<float>(frameHeight);
  }
  cl.PushFragmentUniforms(0, &u, sizeof(u));
  cl.Draw(3, 0);
  cl.EndRendering();
}

void GfxPlayer::Impl::RunFog(rhi::CommandList& cl, const SsxGfxPass& pass) {
  BeginTarget(cl, -1, rhi::LoadOp::Load, false);
  ScissorRect(cl, -1, pass.rect);
  PipelineKey key;
  key.program = Program::Fog;
  key.blend = true;
  // colour * w + fog * (1 - w), with w the shader's alpha; the frame's alpha is kept.
  key.blendState = {rhi::BlendOp::Add, rhi::BlendFactor::OneMinusSrcAlpha, rhi::BlendFactor::SrcAlpha,
                    rhi::BlendOp::Add, rhi::BlendFactor::Zero, rhi::BlendFactor::One};
  cl.SetPipeline(Pipeline(key));
  const rhi::TextureSamplerBinding binding{frameDepth, Sampler(true, true, false, false, false)};
  cl.SetFragmentSamplers(0, &binding, 1);
  FogUniforms u{};
  u.indexScale = pass.fog_index_scale;
  u.nearIndex = pass.fog_near;
  u.farIndex = pass.fog_far;
  u.exponent = static_cast<float>(pass.fog_exponent);
  u.density = pass.fog_density;
  std::memcpy(u.colour, pass.colour, sizeof(u.colour));
  u.reversed = depthReversed ? 1.0f : 0.0f;
  cl.PushFragmentUniforms(0, &u, sizeof(u));
  cl.Draw(3, 0);
  cl.EndRendering();
}

void GfxPlayer::Impl::CopyFrameAside(rhi::CommandList& cl) {
  rhi::RenderPassDesc copy;
  copy.color = frameCopy;
  copy.colorLoad = rhi::LoadOp::DontCare;
  cl.BeginRendering(copy);
  PipelineKey key;
  key.program = Program::Post;
  key.colour = kColourFormat;
  cl.SetPipeline(Pipeline(key));
  const rhi::TextureSamplerBinding binding{frameColour, Sampler(true, true, false, false, false)};
  cl.SetFragmentSamplers(0, &binding, 1);
  PostUniforms u{};
  u.mode = 2;
  cl.PushFragmentUniforms(0, &u, sizeof(u));
  cl.Draw(3, 0);
  cl.EndRendering();
}

void GfxPlayer::Impl::RunTint(rhi::CommandList& cl, const SsxGfxPass& pass) {
  // The frame copied aside, then drawn back through the tint.
  CopyFrameAside(cl);
  BeginTarget(cl, -1, rhi::LoadOp::Load, false);
  ScissorRect(cl, -1, pass.rect);
  const float scale[4] = {pass.tint_scale[0], pass.tint_scale[1], pass.tint_scale[2], pass.colour[3]};
  Copy(cl, frameCopy, kColourFormat, scale, pass.tint_add, false);
  cl.EndRendering();
}

GfxPlayer::GfxPlayer(rhi::Device& device) : impl_(std::make_unique<Impl>(device)) {}
GfxPlayer::~GfxPlayer() = default;

bool GfxPlayer::Init() {
  Impl& s = *impl_;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_draw), 0, 0, s.drawVs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_FRAGMENT(game_draw), 3, 1, s.drawFs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_visible), 1, 1, s.visibleVs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_skin), 0, 1, s.skinVs, 2)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_maps), 0, 1, s.mapsVs, 2)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_FRAGMENT(game_maps), 5, 2, s.mapsFs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_relief), 0, 1, s.reliefVs, 2)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_relief_strip), 0, 0, s.reliefStripVs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_FRAGMENT(game_relief), 4, 2, s.reliefFs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_post), 0, 0, s.postVs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_FRAGMENT(game_post), 1, 1, s.postFs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_VERTEX(game_fog), 0, 0, s.fogVs)) return false;
  if (!rhi::CreateEmbeddedShader(s.device, SSX_SHADER_FRAGMENT(game_fog), 1, 1, s.fogFs)) return false;
  s.white = s.device.CreateTexture({.width = 1, .height = 1, .format = kColourFormat, .debugName = "game white"});
  const u8 white[4] = {255, 255, 255, 255};
  s.device.UpdateTexture(s.white, {0, 0, 1, 1}, white, sizeof(white));
  return true;
}

void GfxPlayer::SetRenderScale(int scale) { impl_->renderScale = std::clamp(scale, 1, 8); }

void GfxPlayer::SetLook(float brightness, float sharpness) {
  impl_->look[0] = std::clamp(sharpness, 0.0f, 1.0f);
  impl_->look[1] = 1.0f / std::max(brightness, 1.0f), impl_->look[2] = std::clamp(brightness, 0.0f, 1.0f);
}

int GfxPlayer::ScaleToFill(float width, float height) const {
  // Before the first frame its size isn't known. This is about that of the games of the PS2's time, and is put right with it.
  const float w = impl_->frameWidth > 0 ? static_cast<float>(impl_->frameWidth) : 640.0f;
  const float h = impl_->frameHeight > 0 ? static_cast<float>(impl_->frameHeight) : 448.0f;
  constexpr float kNear = 0.02f;  // a few pixels short of it can't be seen, and aren't worth a whole step more
  return std::clamp(static_cast<int>(std::ceil(std::max(width / w, height / h) - kNear)), 1, 8);
}

void GfxPlayer::FrameSize(int& width, int& height) const {
  width = impl_->frameWidth;
  height = impl_->frameHeight;
}

void GfxPlayer::ForgetMeshes() { impl_->meshes.Clear(); }

bool GfxPlayer::HasPicture() const { return impl_->hasPicture; }
rhi::TextureHandle GfxPlayer::PictureTexture() const { return impl_->picture; }
rhi::TextureHandle GfxPlayer::DepthTexture() const { return impl_->frameDepth; }

void GfxPlayer::Play(rhi::CommandList& cl, const SsxGfxFrame& frame) {
  Impl& s = *impl_;
  s.depthReversed = frame.depth_reversed != 0;
  s.EnsureTargets(frame.width, frame.height);
  s.EnsureBuffers(frame);
  if (frame.vertex_count > 0) cl.UploadBuffer(s.vertices, 0, frame.vertices, frame.vertex_count * sizeof(SsxGfxVertex));
  if (frame.index_count > 0) cl.UploadBuffer(s.indices, 0, frame.indices, frame.index_count * sizeof(u32));
  if (frame.row_count > 0) cl.UploadBuffer(s.rows, 0, frame.rows, u64{frame.row_count} * sizeof(Row));
  s.meshes.Apply(cl, frame);
  s.ApplyTextureCommands(cl, frame);
  for (u32 i = 0; i < frame.pass_count; ++i) {
    const SsxGfxPass& pass = frame.passes[i];
    switch (pass.kind) {
      case SSX_GFX_PASS_DRAWS: s.RunDraws(cl, frame, pass); break;
      case SSX_GFX_PASS_CLEAR: s.RunClear(cl, pass); break;
      case SSX_GFX_PASS_GRAB: s.RunGrab(cl, pass); break;
      case SSX_GFX_PASS_FOG: s.RunFog(cl, pass); break;
      case SSX_GFX_PASS_TINT: s.RunTint(cl, pass); break;
      case SSX_GFX_PASS_CAPTURE: s.RunCapture(cl, pass); break;
      default: break;
    }
  }
  if (!frame.skip || !s.hasPicture) {
    rhi::RenderPassDesc rp;
    rp.color = s.picture;
    rp.colorLoad = rhi::LoadOp::DontCare;
    cl.BeginRendering(rp);
    const float scale[4] = {frame.display_scale[0], frame.display_scale[1], frame.display_scale[2], 1.0f};
    s.Copy(cl, s.frameColour, kColourFormat, scale, nullptr, false);
    cl.EndRendering();
    s.hasPicture = true;
  }
}

void GfxPlayer::DrawPicture(rhi::CommandList& cl, float x, float y, float width, float height) {
  Impl& s = *impl_;
  if (!s.hasPicture) return;
  u32 bw = 0, bh = 0;
  s.device.GetBackbufferSize(bw, bh);
  cl.SetViewport(x, y, width, height);
  cl.SetScissor(static_cast<i32>(x), static_cast<i32>(y), static_cast<u32>(width), static_cast<u32>(height));
  const float one[4] = {1.0f, 1.0f, 1.0f, 1.0f};
  s.Copy(cl, s.picture, s.device.GetBackbufferFormat(), one, nullptr, true, true);
  cl.SetViewport(0.0f, 0.0f, static_cast<float>(bw), static_cast<float>(bh));
  cl.SetScissor(0, 0, bw, bh);
}

}  // namespace ssx::host
