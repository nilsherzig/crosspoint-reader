#pragma once
#include <HalGPIO.h>
struct MappedInputManager {
  enum class Button {
    Back,
    Confirm,
    Left,
    Right,
    Up,
    Down,
    Power,
    PageBack,
    PageForward,
    NavNext,
    NavPrevious,
    ScreenLeft,
    ScreenRight,
    ScreenUp,
    ScreenDown
  };
  enum class SwipeDir { None, Left, Right, Up, Down };
  struct Labels {
    const char *btn1, *btn2, *btn3, *btn4;
  };
  bool hasTouch() const { return gpio.hasTouch(); }
  bool wasReleased(Button) const { return false; }
  bool wasPressed(Button) const { return false; }
  bool isPressed(Button) const { return false; }
  bool wasLongPressed(Button, unsigned long) const { return false; }
  bool wasScreenTapped(int&, int&) const { return false; }
  bool wasScreenLongPress(int&, int&) const { return false; }
  bool isScreenTouchHeld(int&, int&) const { return false; }
  bool wasScreenTouchDown(int&, int&) const { return false; }
  bool wasScreenTouchReleased() const { return false; }
  SwipeDir wasSwipe(int* = nullptr, int* = nullptr) const { return SwipeDir::None; }
  Labels mapLabels(const char* a, const char* b, const char* c, const char* d) const { return {a, b, c, d}; }
  Labels mapDirectionalLabels(const char* a, const char* b, const char* c, const char* d, const char*,
                              const char*) const {
    return {a, b, c, d};
  }
};
