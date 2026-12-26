#pragma once

#include "ssx/online/course.h"
#include "ssx/online/figure.h"
#include "ssx/online/placement.h"
#include "ssx/rhi/device.h"

#include <array>
#include <span>
#include <vector>

namespace ssx::online {

// Figures that stay on the graphics card whole. For each picture they only need to be told where their bones are, how much
// of each shape there is and what light is on them (course_figure.hlsl); a rider worked out vertex by vertex on the CPU
// took more of a race's time than anything else. A CPU rasteriser reads the same rows by their numbers, or calls
// PoseFigure.
class FigureMeshes {
public:
  static constexpr int kBlends = 4;  // CourseBlend

  explicit FigureMeshes(rhi::Device& device) : device_(device) {}
  ~FigureMeshes();
  FigureMeshes(const FigureMeshes&) = delete;
  FigureMeshes& operator=(const FigureMeshes&) = delete;

  // `course`: a pipeline for the course's own surfaces with each CourseBlend. Figures are drawn by the same rules.
  bool Init(const std::array<rhi::GraphicsPipelineDesc, kBlends>& course);
  // Takes a figure (ValidFigure). Returns its number.
  u32 Add(const Figure& figure);
  void Clear();

  // A new picture: nobody is in it yet.
  void Begin();
  struct Placed {
    u32 number = 0;   // for the calls below
    Vec3 low, high;   // a box it is in
  };
  // Puts one there, as PoseFigure would.
  Placed Place(u32 figure, std::span<const Placement> bones, std::span<const float> shapes, const LightAround& light, float rim, Vec3 eye);
  // Before the frame's passes.
  void Upload(rhi::CommandList& cl);

  rhi::PipelineHandle Pipeline(CourseBlend blend) const { return pipelines_[static_cast<size_t>(blend)]; }
  rhi::PipelineHandle ShapePipeline() const { return shapePipeline_; }  // as seen from above; how dark goes in fragment uniform 0
  // Binds what one that was placed is drawn from, after its pipeline, and tells the shader who it is. `square`: the part of
  // the ground to draw from above.
  void Bind(rhi::CommandList& cl, u32 number) const;
  void Tell(rhi::CommandList& cl, u32 number, float nearer, const float (*square)[3] = nullptr) const;

private:
  struct Vertex {
    Vec3 position, normal;
    Vec2 uv;
    float firstShift = 0.0f, shiftCount = 0.0f;
    float shares[3] = {};
    u8 bones[4] = {};
  };
  struct Row {
    float v[4] = {};
  };
  struct Shift {
    Vec3 by;
    u32 shape = 0;
  };
  struct Box {
    Vec3 low, high;
    bool any = false;
  };
  struct Mesh {
    rhi::BufferHandle vertices, indices, shifts;
    std::vector<Vertex> vertexData;  // until uploaded
    std::vector<u32> indexData;
    std::vector<Shift> shiftData;
    std::vector<Placement> intoBones;
    std::vector<Box> boxes;  // of what each bone pulls along, in the model's space
    size_t shapes = 0;
  };
  struct Uniforms {
    u32 bones = 0, boneCount = 0, light = 0, weights = 0;
    float eye[3] = {};
    float rim = 0.0f;
    float square[4] = {};
    float nearer = 0.0f, above = 0.0f;
    float unused[2] = {};
  };
  struct Now {
    u32 figure = 0;
    Uniforms uniforms;
  };

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, shapeShader_;
  rhi::PipelineHandle pipelines_[kBlends], shapePipeline_;
  std::vector<Mesh> meshes_;
  std::vector<Now> now_;
  std::vector<Row> rows_;
  rhi::BufferHandle rowBuffer_;
  size_t rowSpace_ = 0;  // bytes
};

}  // namespace ssx::online
