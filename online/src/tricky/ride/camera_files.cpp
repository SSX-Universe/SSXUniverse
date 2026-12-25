#include "camera_files.h"

#include "ai/boarder.h"
#include "camera/bxcamera.h"
#include "camera/camdirector.h"
#include "camera/camfile.h"
#include "camera/camregion.h"
#include "main/gamedata.h"
#include "outside.h"

#include <cmath>
#include <cstring>
#include <span>

namespace ssx::online::tricky {
namespace {

template <class T>
T* At(std::vector<u8>& file, i32 offset) {
  if (offset < 0 || offset % 4 != 0 || file.size() < sizeof(T) || static_cast<size_t>(offset) > file.size() - sizeof(T)) return nullptr;
  return reinterpret_cast<T*>(file.data() + offset);
}

template <size_t N>
void End(char (&name)[N]) { name[N - 1] = 0; }

void Good(float& value, float low, float high, float otherwise) {
  if (!(value >= low && value <= high)) value = otherwise;
}
void GoodTarget(int& target) {
  if (target < 0 || target >= NUM_CAMERA_TARGETS) target = 0;
}

constexpr float kFar = 1e7f, kTurns = 100.0f;

void Good(ride::tCamDataValues& v) {
  GoodTarget(v.Target);
  if (v.Bone < ride::kCamFollow_Root || v.Bone > ride::kRiderJoint_Foot1) v.Bone = ride::kCamFollow_Board;
  if (v.StageArea < 0 || v.StageArea > ride::kCamStageArea_Finish) v.StageArea = ride::kCamStageArea_None;
  for (float* place : {&v.X, &v.Y, &v.Z}) Good(*place, -kFar, kFar, 0.0f);
  Good(v.SmoothFrames, 0.0f, 1e4f, 0.0f);
  Good(v.Distance, -kFar, kFar, 500.0f), Good(v.BoostDistance, -kFar, kFar, 0.0f);
  Good(v.Yaw, -kTurns, kTurns, 0.0f), Good(v.Pitch, -kTurns, kTurns, 0.0f);
  Good(v.MinPitch, -kTurns, kTurns, -1.5f), Good(v.MaxPitch, -kTurns, kTurns, 1.5f);
  for (float* divisor : {&v.DownhillDivisor, &v.UphillDivisor}) {
    if (!(std::abs(*divisor) > 1e-3f && std::abs(*divisor) < kFar)) *divisor = 1.0f;
  }
  v.ShakeTime = 0.0f;  // only the running game sets it
  Good(v.ShakeStrength, -kFar, kFar, 0.0f);
}

void Good(ride::tCamLookValues& v) {
  GoodTarget(v.Target);
  if (v.Bone < ride::kCamLook_AboveBoard || v.Bone > ride::kRiderJoint_Foot1) v.Bone = ride::kCamLook_Root;
  for (float* offset : {&v.Offset.Vector.X, &v.Offset.Vector.Y, &v.Offset.Vector.Z}) Good(*offset, -kFar, kFar, 0.0f);
  for (float* angle : {&v.Yaw, &v.Pitch, &v.Roll}) Good(*angle, -kTurns, kTurns, 0.0f);
  Good(v.FieldOfView, 1e-3f, 1e4f, 1.4f), Good(v.TurnFrames, 0.0f, 1e4f, 1.0f), Good(v.ZoomDistance, 0.0f, kFar, 500.0f);
  if (!(std::abs(v.LeanDivisor) > 1e-3f && std::abs(v.LeanDivisor) < kFar)) v.LeanDivisor = 1.0f;
}

}  // namespace

std::string CameraFileOf(int venue) {
  switch (venue) {  // getTrackName in camera/camcontrol.cpp
    case ride::kVenueAlaska: return "ALASKA";
    case ride::kVenueSnowdream: return "SNOWDREA";
    case ride::kVenueMesablanca: return "MESABLAN";
    case ride::kVenueElysiumAlps: return "ELYSIUM";
    case ride::kVenueTokyoMegaplex: return "TOKYO";
    case ride::kVenueAlohaIceJam: return "ALOHA";
    case ride::kVenueUntracked: return "UNTRACKE";
    case ride::kVenueMerquryCity: return "MERQURY";
    case ride::kVenuePipedream: case ride::kVenueBigAirDome: return "PIPEDREA";
    case ride::kVenueTrickTutorial: return "TRICK";
    case ride::kVenueGaribaldi: return "GARIBALD";
    default: return "";
  }
}

bool ReadyCameraFile(std::vector<u8>& file, std::string* error) {
  static_assert(sizeof(ride::tCamFileHeader) == 0x20 && sizeof(ride::tCamFileRecord) == 0x20 && sizeof(ride::tCamDataPair) == 0x174);
  static_assert(sizeof(ride::tCamDirectorData) == 0x374 && sizeof(ride::tCamPathData) == 0x134 && sizeof(ride::tCamRegionData) == 0x194);
  const auto fail = [&](const char* why) {
    if (error) *error = why;
    return false;
  };
  const auto* header = At<ride::tCamFileHeader>(file, 0);
  if (!header) return fail("it is too short");
  const size_t most = file.size() / sizeof(ride::tCamFileRecord);
  for (int kind = 0; kind < ride::kCamFile_NumKinds; ++kind) {
    size_t steps = 0;
    for (i32 at = header->First[kind]; at != -1;) {
      auto* record = At<ride::tCamFileRecord>(file, at);
      if (!record || ++steps > most) return fail("its records don't follow each other");
      if (record->Data != at + static_cast<i32>(sizeof(ride::tCamFileRecord))) return fail("a record isn't where its name is");
      End(record->Name);
      switch (kind) {
        case ride::kCamFile_Camera: {
          auto* camera = At<ride::tCamDataPair>(file, record->Data);
          if (!camera) return fail("a camera is outside of it");
          Good(camera->OwnValues), Good(camera->Look.OwnValues);
          Good(camera->NearPlane, 1.0f, 1e5f, 10.0f);
          break;
        }
        case ride::kCamFile_DirectorScript: {
          auto* script = At<ride::tCamDirectorData>(file, record->Data);
          if (!script || script->Count < 0 || script->Count > static_cast<int>(std::size(script->Cues))) return fail("a script has too many parts");
          for (ride::tCamDirectorCue& cue : script->Cues) {
            End(cue.Name);
            Good(cue.Speed, 0.0f, kFar, 1000.0f), Good(cue.Chance, -1e4f, 1e4f, 0.0f);
            Good(cue.Start, 0.0f, 1e6f, 0.0f), Good(cue.End, 0.0f, 1e6f, 0.0f);
          }
          break;
        }
        case ride::kCamFile_Path: {
          auto* path = At<ride::tCamPathData>(file, record->Data);
          if (!path || path->Count < 0 || path->Count > static_cast<int>(std::size(path->Names))) return fail("a path has too many cameras");
          for (auto& name : path->Names) End(name);
          Good(path->Speed, 0.0f, kFar, 1000.0f);
          break;
        }
        case ride::kCamFile_Region: {
          auto* region = At<ride::tCamRegionData>(file, record->Data);
          if (!region) return fail("a region is outside of it");
          Good(region->OwnValues);
          End(region->EnterScript), End(region->LeaveScript), End(region->InsideScript);
          GoodTarget(region->Target);
          if (region->StageArea < 0 || region->StageArea > ride::kCamStageArea_Finish) region->StageArea = ride::kCamStageArea_None;
          Good(region->Radius, 0.0f, kFar, 0.0f), Good(region->Length, 1e-3f, kFar, 1.0f);
          Good(region->Yaw, -kTurns, kTurns, 0.0f), Good(region->Pitch, -kTurns, kTurns, 0.0f);
          break;
        }
        default: break;  // animations and scenes, which nothing here reads
      }
      at = record->Next;
    }
  }
  return true;
}

}  // namespace ssx::online::tricky
