#include "figure_meshes.h"

#include "ssx/rhi/embedded_shader.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

SSX_DECLARE_SHADER(course_figure)

namespace ssx::online {

FigureMeshes::~FigureMeshes() {
  Clear();
  if (rowBuffer_) device_.DestroyBuffer(rowBuffer_);
  for (const rhi::PipelineHandle p : {pipelines_[0], pipelines_[1], pipelines_[2], pipelines_[3], shapePipeline_}) {
    if (p) device_.DestroyPipeline(p);
  }
  for (const rhi::ShaderHandle s : {vertexShader_, shapeShader_}) {
    if (s) device_.DestroyShader(s);
  }
}

bool FigureMeshes::Init(const std::array<rhi::GraphicsPipelineDesc, kBlends>& course) {
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_VERTEX(course_figure), 0, 2, vertexShader_, 2)) return false;
  if (!rhi::CreateEmbeddedShader(device_, SSX_SHADER_FRAGMENT(course_figure), 0, 1, shapeShader_)) return false;
  const auto asFigure = [&](rhi::GraphicsPipelineDesc desc) {
    desc.vertexShader = vertexShader_;
    desc.vertexStride = sizeof(Vertex);
    desc.vertexAttributes = {
        {.location = 0, .format = rhi::VertexFormat::Float3, .offset = offsetof(Vertex, position)},
        {.location = 1, .format = rhi::VertexFormat::Float3, .offset = offsetof(Vertex, normal)},
        {.location = 2, .format = rhi::VertexFormat::Float4, .offset = offsetof(Vertex, uv)},
        {.location = 3, .format = rhi::VertexFormat::Float3, .offset = offsetof(Vertex, shares)},
        {.location = 4, .format = rhi::VertexFormat::UByte4_Unorm, .offset = offsetof(Vertex, bones)},
    };
    return desc;
  };
  for (size_t i = 0; i < kBlends; ++i) {
    rhi::GraphicsPipelineDesc desc = asFigure(course[i]);
    desc.debugName = "course figure";
    pipelines_[i] = device_.CreateGraphicsPipeline(desc);
    if (!pipelines_[i]) return false;
  }
  rhi::GraphicsPipelineDesc shape = asFigure({});
  shape.fragmentShader = shapeShader_;
  shape.colorFormat = rhi::Format::RGBA8_Unorm;
  shape.debugName = "figure from above";
  shapePipeline_ = device_.CreateGraphicsPipeline(shape);
  return shapePipeline_.IsValid();
}

u32 FigureMeshes::Add(const Figure& figure) {
  Mesh& mesh = meshes_.emplace_back();
  mesh.intoBones = figure.intoBones;
  mesh.boxes.resize(figure.intoBones.size());
  mesh.indexData = figure.indices;
  mesh.shapes = figure.shapes.size();

  // Every vertex has its shifts in one piece.
  std::vector<u32> first(figure.vertices.size() + 1);
  for (const FigureShape& shape : figure.shapes) {
    for (const FigureShape::Shift& s : shape.shifts) ++first[s.vertex + 1];
  }
  for (size_t v = 0; v + 1 < first.size(); ++v) first[v + 1] += first[v];
  mesh.shiftData.resize(std::max<size_t>(first.back(), 1));  // a buffer can't be empty
  std::vector<u32> next(first.begin(), first.end() - 1);
  for (size_t i = 0; i < figure.shapes.size(); ++i) {
    for (const FigureShape::Shift& s : figure.shapes[i].shifts) mesh.shiftData[next[s.vertex]++] = {s.by, static_cast<u32>(i)};
  }

  for (size_t i = 0; i < figure.vertices.size(); ++i) {
    const FigureVertex& v = figure.vertices[i];
    Vertex& to = mesh.vertexData.emplace_back();
    to.position = v.position, to.normal = v.normal, to.uv = v.uv;
    to.firstShift = static_cast<float>(first[i]), to.shiftCount = static_cast<float>(first[i + 1] - first[i]);
    // Where it can be bent to at most.
    Vec3 low = v.position, high = v.position;
    for (u32 s = first[i]; s < first[i + 1]; ++s) {
      const Vec3 by = mesh.shiftData[s].by;
      low = low + Vec3{std::min(by.x, 0.0f), std::min(by.y, 0.0f), std::min(by.z, 0.0f)};
      high = high + Vec3{std::max(by.x, 0.0f), std::max(by.y, 0.0f), std::max(by.z, 0.0f)};
    }
    for (size_t k = 0; k < 3 && v.shares[k] > 0.0f; ++k) {
      to.bones[k] = v.bones[k], to.shares[k] = v.shares[k];
      Box& box = mesh.boxes[v.bones[k]];
      box.low = box.any ? Vec3{std::min(box.low.x, low.x), std::min(box.low.y, low.y), std::min(box.low.z, low.z)} : low;
      box.high = box.any ? Vec3{std::max(box.high.x, high.x), std::max(box.high.y, high.y), std::max(box.high.z, high.z)} : high;
      box.any = true;
    }
  }
  const auto make = [&](size_t bytes, rhi::BufferUsage usage, const char* name) { return device_.CreateBuffer({std::max<size_t>(bytes, 16), usage, name}); };
  mesh.vertices = make(mesh.vertexData.size() * sizeof(Vertex), rhi::BufferUsage::Vertex, "figure vertices");
  mesh.indices = make(mesh.indexData.size() * sizeof(u32), rhi::BufferUsage::Index, "figure indices");
  mesh.shifts = make(mesh.shiftData.size() * sizeof(Shift), rhi::BufferUsage::Storage, "figure shifts");
  return static_cast<u32>(meshes_.size() - 1);
}

void FigureMeshes::Clear() {
  for (const Mesh& mesh : meshes_) {
    for (const rhi::BufferHandle b : {mesh.vertices, mesh.indices, mesh.shifts}) {
      if (b) device_.DestroyBuffer(b);
    }
  }
  meshes_.clear();
  Begin();
}

void FigureMeshes::Begin() {
  now_.clear();
  rows_.clear();
}

FigureMeshes::Placed FigureMeshes::Place(u32 figure, std::span<const Placement> bones, std::span<const float> shapes, const LightAround& light, float rim, Vec3 eye) {
  const Mesh& mesh = meshes_[figure];
  Placed placed{.number = static_cast<u32>(now_.size())};
  Uniforms& u = now_.emplace_back(Now{.figure = figure}).uniforms;
  const auto row = [&](Vec3 v, float w = 0.0f) { rows_.push_back({{v.x, v.y, v.z, w}}); };
  u.bones = static_cast<u32>(rows_.size()), u.boneCount = static_cast<u32>(mesh.intoBones.size());
  bool any = false;
  for (size_t i = 0; i < mesh.intoBones.size(); ++i) {
    const Placement at = Combine(mesh.intoBones[i], i < bones.size() ? bones[i] : Placement{});
    row({at.x.x, at.y.x, at.z.x}, at.offset.x);
    row({at.x.y, at.y.y, at.z.y}, at.offset.y);
    row({at.x.z, at.y.z, at.z.z}, at.offset.z);
    const Box& box = mesh.boxes[i];
    if (!box.any) continue;
    // A vertex lies between where each of its bones would put it, so all of it is within what they take together.
    const Vec3 middle = at.Point((box.low + box.high) * 0.5f), half = (box.high - box.low) * 0.5f;
    const Vec3 reach{std::abs(at.x.x) * half.x + std::abs(at.y.x) * half.y + std::abs(at.z.x) * half.z, std::abs(at.x.y) * half.x + std::abs(at.y.y) * half.y + std::abs(at.z.y) * half.z,
                     std::abs(at.x.z) * half.x + std::abs(at.y.z) * half.y + std::abs(at.z.z) * half.z};
    const Vec3 low = middle - reach, high = middle + reach;
    placed.low = any ? Vec3{std::min(placed.low.x, low.x), std::min(placed.low.y, low.y), std::min(placed.low.z, low.z)} : low;
    placed.high = any ? Vec3{std::max(placed.high.x, high.x), std::max(placed.high.y, high.y), std::max(placed.high.z, high.z)} : high;
    any = true;
  }
  u.light = static_cast<u32>(rows_.size());
  for (const Vec3 term : light.terms) row(term);
  for (const LightAround::Beam& b : light.beams) row(b.from), row(b.colour);
  u.weights = static_cast<u32>(rows_.size());
  rows_.resize(rows_.size() + (mesh.shapes + 3) / 4);
  for (size_t i = 0; i < std::min(mesh.shapes, shapes.size()); ++i) rows_[u.weights + i / 4].v[i % 4] = shapes[i] > 0.01f ? shapes[i] : 0.0f;
  u.eye[0] = eye.x, u.eye[1] = eye.y, u.eye[2] = eye.z, u.rim = rim;
  return placed;
}

void FigureMeshes::Upload(rhi::CommandList& cl) {
  for (Mesh& mesh : meshes_) {
    if (mesh.shiftData.empty()) continue;
    if (!mesh.vertexData.empty()) cl.UploadBuffer(mesh.vertices, 0, mesh.vertexData.data(), mesh.vertexData.size() * sizeof(Vertex));
    if (!mesh.indexData.empty()) cl.UploadBuffer(mesh.indices, 0, mesh.indexData.data(), mesh.indexData.size() * sizeof(u32));
    cl.UploadBuffer(mesh.shifts, 0, mesh.shiftData.data(), mesh.shiftData.size() * sizeof(Shift));
    mesh.vertexData = {}, mesh.indexData = {}, mesh.shiftData = {};
  }
  const size_t bytes = rows_.size() * sizeof(Row);
  if (bytes == 0) return;
  if (bytes > rowSpace_ || bytes * 8 < rowSpace_) {  // it grows with who is there, and shrinks again when far too big
    if (rowBuffer_) device_.DestroyBuffer(rowBuffer_);
    rowSpace_ = bytes + bytes / 2;
    rowBuffer_ = device_.CreateBuffer({rowSpace_, rhi::BufferUsage::Storage, "figure rows"});
  }
  cl.UploadBuffer(rowBuffer_, 0, rows_.data(), bytes);
}

void FigureMeshes::Bind(rhi::CommandList& cl, u32 number) const {
  const Mesh& mesh = meshes_[now_[number].figure];
  cl.SetVertexBuffer(mesh.vertices, 0);
  cl.SetIndexBuffer(mesh.indices, 0, rhi::IndexType::U32);
  const rhi::BufferHandle read[2] = {rowBuffer_, mesh.shifts};
  cl.SetVertexStorageBuffers(0, read, 2);
}

void FigureMeshes::Tell(rhi::CommandList& cl, u32 number, float nearer, const float (*square)[3]) const {
  Uniforms u = now_[number].uniforms;
  u.nearer = nearer;
  if (square) std::copy_n(*square, 3, u.square), u.above = 1.0f;
  cl.PushVertexUniforms(1, &u, sizeof(u));
}

}  // namespace ssx::online
