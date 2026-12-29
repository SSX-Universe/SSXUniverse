#pragma once

#include "ssx/online/course.h"
#include "ssx/online/course_renderer.h"
#include "ssx/online/free_camera.h"
#include "ssx/rhi/device.h"

#include <random>
#include <span>
#include <vector>

namespace ssx::online {

// Draws what hangs in a course's air (course_effects.h), over the finished course: pictures facing the eye, made afresh
// every frame. They test the course's depth in their shader, which a CPU rasteriser would do where it tests its own.
class Sprites {
public:
  explicit Sprites(rhi::Device& device) : device_(device) {}
  ~Sprites();
  Sprites(const Sprites&) = delete;
  Sprites& operator=(const Sprites&) = delete;

  bool Init(rhi::Format colourFormat);
  void SetCourse(const Course& course);

  struct Now {
    const CameraView& view;
    float aspect;  // the picture's width over its height
    double time;   // the course's
    float dt;
    const std::vector<Placement>& motions;
    const CourseSun& sun;
    const CourseSnowfall& snowfall;
    float glitter;  // the part of the glints that shows
    const ThingsNow& things;
    std::span<const CourseFigure> figures;  // for what they throw up
    u32 firstSpray, sprayCount;             // where its pictures are in the textures
    CourseAirDrawn drawn;                   // what the course's own picture already has
  };
  // Outside a render pass: makes and uploads this moment's sprites.
  void Prepare(rhi::CommandList& cl, const Now& now);
  // Whether there is something that lies on the ground, to be drawn before the riders are.
  bool AnyOnGround() const;
  // In a render pass on the course's colours, without its depth, which is read instead: what lies on the ground, or all the rest.
  // `textures` are the course's, and `plain` is all white, for what has no picture.
  void Draw(rhi::CommandList& cl, bool onGround, const float (&clipRows)[4][4], Vec3 eye, float nearPlane, rhi::TextureHandle depth, u32 width, u32 height,
            std::span<const rhi::TextureHandle> textures, rhi::TextureHandle plain) const;

private:
  struct Vertex {
    Vec3 position;
    Vec2 uv;
    float colour[4];
    float seen[4];
    float edge[2];
  };
  struct Batch {
    i32 texture;  // below 0 for plain colour
    SpriteBlend blend;
    u32 firstIndex, indexCount;
    bool repeats = false;  // the picture, past its ends
    bool onGround = false;
  };
  struct Sprite {
    i32 texture = -1;
    SpriteBlend blend = SpriteBlend::Alpha;
    Vec3 place;
    float halfWidth = 1.0f, halfHeight = 1.0f;
    float angle = 0.0f;
    Vec2 uvFrom{0, 0}, uvTo{1, 1};
    std::array<float, 4> colour{1, 1, 1, 1};
    Vec3 seen;
    float seenAround = 0.0f;  // 0: always seen whole
    float softness = 0.0f;    // below 0: not cut off by what is in front
    bool endless = false;     // as far away as the sky
  };
  void Add(const Sprite& sprite);
  void AddPuffs();
  void AddEmitter(const CourseEmitter& emitter, u32 number, const CourseBurst* burst = nullptr);
  void AddSpray(const RiderSpray& spray, float back, i32 viewer, u32 firstPicture, u32 pictures);
  void AddSnow(const CourseSnowfall& snowfall, float dt);
  void AddEvenSnow(const CourseSnowfall& snowfall, float dt);
  void AddHalos(const std::vector<CourseHalo>& halos, const std::vector<Placement>& motions);
  void AddFlashes();
  void AddGlints(float part);
  void AddSun(const CourseSun& sun);
  void AddRays(const CourseSun& sun, float x, float y, Vec3 seen, float seenAround);
  float Random() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(random_); }

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::PipelineHandle pipelines_[4];  // by SpriteBlend
  rhi::SamplerHandle pictureSampler_, repeatSampler_, depthSampler_;
  rhi::BufferHandle vertexBuffer_, indexBuffer_;
  size_t vertexSpace_ = 0, indexSpace_ = 0;  // sprites they hold
  std::vector<Vertex> vertices_;
  std::vector<Batch> batches_;

  std::vector<CourseHalo> halos_;
  CourseLook look_;
  std::vector<CourseFlare> flares_;
  std::vector<CourseSunRay> sunRays_;
  std::vector<CoursePuff> puffs_;
  std::vector<CourseEmitter> emitters_;
  std::vector<CourseFlashes> flashes_;
  std::vector<CourseGlint> glints_;
  std::vector<CourseGlints> glintGroups_;
  i32 flake_ = -1, glint_ = -1;

  // The view being prepared.
  Vec3 eye_, forward_, right_, up_;
  float halfHeight_ = 1.0f, aspect_ = 1.0f;  // of the picture, a metre away
  double time_ = 0.0;
  std::vector<std::pair<float, u32>> order_;

  // Snow is each player's own: nobody has to see the same flakes. One box of it repeats around the eye.
  struct SnowBox {
    float side;
    bool drifts;
    Vec3 moved, windBefore, windAfter;
    float windLeft = 0.0f, windTime = 0.0f;  // s until it has changed
    std::vector<Vec3> flakes;                // 0 to 1
  };
  std::vector<SnowBox> snow_;
  SnowBox evenSnow_{};  // CourseSnowfall::reach
  std::mt19937 random_{1};
};

}  // namespace ssx::online
