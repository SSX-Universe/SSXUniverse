#pragma once

#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/free_camera.h"
#include "ssx/rhi/device.h"

#include <memory>
#include <vector>

namespace ssx::online {

class Picture;

// Draws a course: its sky, its solid parts, then its see-through ones from back to front, all in the haze, glow and tint
// of where the camera is.
//
// The course stays on the GPU whole, with the solid parts joined by material, so a frame is a few hundred draws
// however much is in view. A CPU rasteriser would want the parts cut into areas and left out when they can't be seen.
class CourseRenderer {
public:
  explicit CourseRenderer(rhi::Device& device);
  ~CourseRenderer();
  CourseRenderer(const CourseRenderer&) = delete;
  CourseRenderer& operator=(const CourseRenderer&) = delete;

  bool Init();
  // Takes a course (ValidCourse) in place of the one it had; the course itself isn't needed afterwards.
  bool SetCourse(const Course& course);

  // Before the frame's render passes: uploads what isn't there yet and gets ready for a picture as big as `area`. `dt`
  // is the time since the last frame, over which haze, glow and tint fade into those of a new area.
  void Prepare(rhi::CommandList& cl, const CameraView& view, const Rect& area, float dt);
  // Draws the backbuffer's `area` (pixels) in passes of its own, which clear all of it to black first.
  void Draw(rhi::CommandList& cl, const CameraView& view, const Rect& area);

private:
  struct Draws {
    u32 material = 0;
    u32 firstIndex = 0;
    u32 indexCount = 0;
    Vec3 centre;
  };
  struct Mesh {
    rhi::BufferHandle vertices;
    rhi::BufferHandle indices;
    std::vector<Draws> solid;    // one per material
    std::vector<Draws> seeThrough;
    std::vector<CourseVertex> vertexData;  // until uploaded
    std::vector<u32> indexData;
  };
  struct Texture {
    rhi::TextureHandle handle;
    bool needsMipmaps = false;
  };
  void Release();
  void BuildMesh(const CourseMesh& from, bool keepOrder, const char* name, Mesh& to);
  rhi::TextureHandle MakeTexture(const Image& image, bool mipmaps, const char* name);
  void DrawList(rhi::CommandList& cl, const std::vector<Draws>& draws, const rhi::PipelineHandle (&pipelines)[4]);

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle worldPipelines_[4], skyPipelines_[4];  // by CourseBlend
  rhi::SamplerHandle samplers_[4];  // bit 0 clamps u, bit 1 v
  rhi::SamplerHandle lightSampler_;
  rhi::TextureHandle white_, noLight_;
  std::unique_ptr<Picture> picture_;

  std::vector<Texture> textures_;
  std::vector<rhi::TextureHandle> lightMaps_;
  std::vector<CourseMaterial> materials_;
  Mesh world_, sky_;
  CourseAreas<CourseFog> fogAreas_;
  CourseAreas<CourseGlow> glowAreas_;
  CourseAreas<CourseTint> tintAreas_;
  CourseFog fog_;  // where the camera is
  CourseGlow glow_;
  CourseTint tint_;
  bool areasSet_ = false;
  std::vector<Draws> sorted_;
};

}  // namespace ssx::online
