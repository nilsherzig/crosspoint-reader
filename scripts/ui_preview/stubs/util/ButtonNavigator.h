#pragma once
struct ButtonNavigator {
  template <class F>
  void onNextPress(F&&) {}
  template <class F>
  void onPreviousPress(F&&) {}
  template <class F>
  void onNextContinuous(F&&) {}
  template <class F>
  void onPreviousContinuous(F&&) {}
  static int nextIndex(int i, int) { return i; }
  static int previousIndex(int i, int) { return i; }
  static int nextPageIndex(int i, int, int) { return i; }
  static int previousPageIndex(int i, int, int) { return i; }
};
