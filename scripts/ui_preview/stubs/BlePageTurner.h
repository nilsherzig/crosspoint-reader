#pragma once
namespace bleturner {
struct Status {
  bool compiledIn;
};
inline Status status() { return {true}; }
inline bool switchOff() { return true; }
}  // namespace bleturner
