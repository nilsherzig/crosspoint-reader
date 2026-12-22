#pragma once
#include <Logging.h>

#include <functional>
#include <memory>
#include <string>

#include "GfxRenderer.h"
#include "MappedInputManager.h"
#include "activities/ActivityResult.h"
class Activity;
struct RenderLock {
  RenderLock() {}
  explicit RenderLock(Activity&) {}
};
class Activity {
 public:
  std::string name;
  GfxRenderer& renderer;
  MappedInputManager& mappedInput;
  Activity(std::string n, GfxRenderer& r, MappedInputManager& m) : name(std::move(n)), renderer(r), mappedInput(m) {}
  virtual ~Activity() = default;
  virtual void onEnter() {}
  virtual void onExit() {}
  virtual void loop() {}
  virtual void render(RenderLock&&) {}
  virtual bool handleHomeGesture() { return false; }
  virtual void requestUpdate(bool = false) {}
  void startActivityForResult(std::unique_ptr<Activity>&&, ActivityResultHandler) {}
  void setResult(ActivityResult&&) {}
  static void finish() {}
  static void onGoHome() {}
};
