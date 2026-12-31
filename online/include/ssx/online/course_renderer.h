#pragma once

#include "ssx/core/math.h"
#include "ssx/online/course.h"
#include "ssx/online/course_picture.h"
#include "ssx/online/figure.h"
#include "ssx/online/free_camera.h"
#include "ssx/online/style.h"
#include "ssx/rhi/device.h"

#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace ssx::online {

class DetailAhead;
class DetailRoom;
class FigureMeshes;
class Marks;
class Picture;
class Sprites;

// Somebody on a board.
struct CourseFigure {
  i32 figure = -1;               // from CourseRenderer::AddFigure; a plain one stands in for -1, with only its board known
  std::vector<Placement> bones;  // of the figure, on the course
  std::vector<float> shapes;     // how much of each of its shapes
  float sun = 1.0f;              // how much of the sun gets to them
  float inside = 0.0f;           // how far they are in a tunnel or the like
  float seen = 1.0f;             // how solid they are, 0 for not there
  bool shadow = true;            // whether they cast one
  bool shown = true;             // or only there to keep their place in the list
  float boardShadow = 0.0f;      // how strong the shadow of what they stand on is beside their own, 0 to 1
  Placement board;      // x its right side, y its front, z up off it
  std::shared_ptr<const RiderSpray> spray;  // null for nothing
  RiderGlow glow;
  std::optional<LightAround> light;         // in place of the course's, as on a stage
  // How deep the ground covers their board (Ground::Covers): they are drawn only as much nearer as that asks for. Nothing if
  // that isn't known: as much as CourseLook::ridersNearer.
  std::optional<float> covered;
  i32 viewer = -1;                          // the rider of whose player this picture is, if they ride: some of the spray is for them alone
  float sprayBack = 0.0f;                   // how much of its last step it is seen before, 0 to 1
};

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
  bool HasAllDetail() const;  // whether nothing of a texture pack is still on its way

  // Takes a figure (ValidFigure) riders can have from now on, until the next course. Returns its number, or -1 for a damaged one.
  i32 AddFigure(const Figure& figure);
  // The pictures of what riders throw up, until the next course.
  void SetSprayPictures(std::span<const Image> pictures);
  // Who is on the course, from now on. Each keeps their place in the list while they are there.
  void SetFigures(std::span<const CourseFigure> figures) { figures_.assign(figures.begin(), figures.end()); }

  // How the course's things are, from now on. Until it is told, they are as the course has them.
  void SetThings(const ThingsNow& things) { things_ = things; }
  // The course as its own game draws it, from now on; null for the course this renderer was given. Then only the riders
  // and what they throw up are drawn here, over that game's picture. `between` is what CoursePicture::Draw gets.
  void SetPicture(CoursePicture* picture, float between = 1.0f) { coursePicture_ = picture, between_ = between; }
  // How far whom the camera follows is in a tunnel or the like, 0 to 1, where it doesn't snow.
  void SetInside(float inside) { inside_ = inside; }
  // How many times as far as usual a course that isn't drawn all at once can be seen (CourseLook::drawDistance).
  void SetRenderDistance(float times) { farSight_ = times; }
  // The whole picture left for right.
  void SetMirrored(bool mirrored) { mirrored_ = mirrored; }
  // How much of the picture shown before stays in the next one (Riders::LastPicture), 0 to 1; for one view only.
  void SetLastPicture(float share);
  // How it snows where the first view's eye is now.
  const CourseSnowfall& Snowfall() const { return views_.empty() ? around_.snowfall : views_[0].snowfall; }

  // Before the frame's render passes: uploads what isn't there yet and gets ready for a picture as big as `area`. `dt`
  // is the time since the last frame, over which haze, glow and tint fade into those of a new area. `time` (seconds) is
  // the course's own: everything that moves is where it belongs at that time, so players who agree on it see the same.
  //
  // A window that several players share has a view for each, numbered from 0: Prepare and Draw for the first, then for the
  // next, with SetFigures and SetInside again before each where they differ.
  void Prepare(rhi::CommandList& cl, const CameraView& view, const Rect& area, double time, float dt, size_t number = 0);
  // Draws the backbuffer's `area` (pixels) in passes of its own, the first view's of which clear all of it to black first.
  void Draw(rhi::CommandList& cl, const CameraView& view, const Rect& area);
  // How the player wants pictures shown: `brightness` 1 as they are, less for darker, more lifts the dark parts and keeps
  // white; `sharpness` 0 (as they are) to 1.
  void SetDisplay(float brightness, float sharpness);

private:
  struct Draws {
    u32 material = 0;
    u32 firstIndex = 0;
    u32 indexCount = 0;
    Vec3 centre;
    i32 motion = -1;
    bool cloth = false;  // in the cloths' buffers
    i32 thing = -1;
    u32 piece = 0;
    float reach = -1.0f;  // how far it goes from `centre` (m), for leaving it out when far away; below 0 it never is
    u8 look = 0;
    u32 copy = 0;  // which of the thing's copies, in a list that has them apart (sorted_)
    float nearer = 0.0f;  // added to its depths, which are near / distance
    i32 figure = -1;      // who it is part of (FigureMeshes::Placed): its indices are in their buffers
    float seen = 1.0f;    // how solid that one is
  };
  // Shapes made afresh every frame. The buffers grow with them, and shrink again when far too big.
  struct Changing {
    rhi::BufferHandle vertices, indices;
    size_t vertexSpace = 0, indexSpace = 0;  // bytes
    std::vector<CourseVertex> vertexData;
    std::vector<u32> indexData;
  };
  struct Mesh {
    rhi::BufferHandle vertices;
    rhi::BufferHandle indices;
    std::vector<Draws> solid;    // one per material, then the moving ones
    std::vector<Draws> seeThrough;
    std::vector<CourseVertex> vertexData;  // until uploaded
    std::vector<u32> indexData;
  };
  struct Texture {
    rhi::TextureHandle handle;
    bool needsMipmaps = false;
  };
  void Release();
  // Where what a draw is part of is now; null if it isn't to be seen.
  const Placement* PlaceOf(const Draws& d) const;
  u32 CopiesOf(const Draws& d) const;
  float StrengthOf(const Draws& d) const;
  i32 PictureOf(const Draws& d) const;
  void MakeSheets();
  void BuildMesh(const CourseMesh& from, bool keepOrder, const char* name, Mesh& to);
  rhi::TextureHandle MakeTexture(const Image& image, bool mipmaps, const char* name);
  void DrawList(rhi::CommandList& cl, const std::vector<Draws>& draws, const Mesh& mesh, const rhi::PipelineHandle (&pipelines)[4]);
  void MakeCloths();
  void MakeCables(const CameraView& view);
  bool mirrored_ = false;
  void MakeFigures(const CameraView& view, float aspect, float dt);
  void MakePlainFigure(const CourseFigure& figure);
  void UploadChanging(rhi::CommandList& cl, Changing& shapes, const char* name);

  rhi::Device& device_;
  rhi::ShaderHandle vertexShader_, fragmentShader_;
  rhi::ShaderHandle shotVertexShader_, shotFragmentShader_;
  rhi::PipelineHandle shotPipeline_;
  rhi::SamplerHandle shotSampler_, shotDepthSampler_;
  CoursePicture* coursePicture_ = nullptr;
  float between_ = 1.0f;
  bool shot_ = false;  // the game's picture is there this frame
  rhi::PipelineHandle worldPipelines_[4], skyPipelines_[4];  // by CourseBlend
  rhi::SamplerHandle samplers_[4];  // bit 0 clamps u, bit 1 v
  rhi::SamplerHandle lightSampler_;
  rhi::TextureHandle white_, noLight_;
  std::unique_ptr<Picture> picture_;
  std::unique_ptr<Sprites> sprites_;
  std::unique_ptr<Marks> marks_;
  std::unique_ptr<FigureMeshes> figureMeshes_;

  // The next of textures_, in as much detail as there is: one that is still to be read (DetailedPicture::later) takes the place of
  // the game's own once it is.
  Texture MakePicture(const Image& image, const char* name);
  void TakeDetail();
  std::unique_ptr<DetailRoom> detailRoom_;
  std::unique_ptr<DetailAhead> detailAhead_;
  std::vector<Texture> textures_;
  std::vector<rhi::TextureHandle> lightMaps_;
  std::vector<CourseMaterial> materials_;
  Mesh world_, sky_;
  std::vector<CourseFlipbook> flipbooks_;
  std::vector<CoursePath> paths_;
  std::vector<CourseMotion> motions_;
  std::vector<CourseThing> standing_;
  ThingsNow things_;
  std::vector<CourseCable> cables_;
  std::vector<CourseCloth> cloths_;
  float gusts_ = 0.0f;
  double time_ = 0.0;
  std::vector<Placement> placements_;  // of the motions, now
  Changing clothShapes_;
  CourseAreas<CourseFog> fogAreas_;
  CourseAreas<CourseGlow> glowAreas_;
  CourseAreas<CourseTint> tintAreas_;
  CourseAreas<CourseSun> sunAreas_;
  CourseAreas<CourseSnowfall> snowfallAreas_;
  CourseAreas<CourseGlitter> glitterAreas_;
  // How it is where a camera is, which goes over into how it is where it gets to.
  struct Around {
    CourseFog fog;
    CourseGlow glow;
    CourseTint tint;
    CourseSun sun;
    CourseSnowfall snowfall;
    CourseGlitter glitter;
  };
  Around around_;              // of the view being drawn
  std::vector<Around> views_;  // of each, by its number, once it has been drawn
  size_t view_ = 0;
  float inside_ = 0.0f;
  std::vector<CourseFigure> figures_;
  // What figures look like: each with the materials of its parts, two for a see-through one.
  struct Looks {
    u32 mesh = 0;  // of figureMeshes_
    std::vector<FigurePart> parts;
    std::vector<u32> materials, glowing;  // of each part; glowing: as light on top (RiderGlow)
  };
  std::vector<Looks> looks_;
  CourseAreas<CourseRiderLight> riderLightAreas_;
  struct Lit {
    CourseRiderLight light;
  };
  std::vector<Lit> lit_;  // the light where each figure is
  std::vector<CourseLamp> lamps_;
  CourseLampMap lampMap_;
  std::vector<const CourseLamp*> lampsNear_;  // those that reach the figure being lit
  CourseLook look_;
  Vec3 eye_;  // of the picture being drawn
  // What it sees: which way it looks, how wide (the tangents of half its angles) and how far.
  Vec3 forward_, right_, up_;
  float wide_ = 1.0f, high_ = 1.0f, farthest_ = 0.0f, farSight_ = 1.0f;
  bool Unseen(const Draws& d, const Placement& placed) const;
  u32 firstSpray_ = 0, sprayCount_ = 0;  // their pictures, in textures_
  std::vector<Draws> figureDraws_;
  std::vector<Draws> freshSeeThrough_;
  u32 plain_ = 0;                  // the material that is only its vertices' colours
  std::vector<Draws> freshDraws_;  // cables, with the cloths
  std::vector<Draws> sorted_;
  std::vector<rhi::TextureHandle> textureHandles_;  // textures_, for the sprites
};

}  // namespace ssx::online
