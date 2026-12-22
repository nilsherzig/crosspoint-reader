# Builds the preview program. preview.py generates the inputs in $(B)/gen first.
D := $(dir $(abspath $(lastword $(MAKEFILE_LIST))))
R := $(abspath $(D)/../..)
B := $(D)build
SDK := $(R)/freeink-sdk/libs
GEN := $(B)/gen

FLAGS := -O1 -g -w -MMD -DFREEINK_DEVICE_X4PRO=1 -DCROSSPOINT_PACKED_BUILTIN_FONTS -DCROSSPOINT_EMULATED=0 \
  $(addprefix -I,$(D)stubs $(D) $(GEN)/i18n $(GEN)/fonts $(R)/src $(R)/lib/ImageOps/include \
    $(addprefix $(R)/lib/,GfxRenderer EpdFont Memory Utf8 OtShaper MiniBidi FsHelpers InflateReader uzlib/src \
      ImageOps hal AsciiText BmpToBmpConverter Epub Epub/Epub Serialization) \
    $(addprefix $(SDK)/,ui/FreeInkUI/include hardware/BoardConfig/include display/FreeInkDisplay/include \
      assets/Icons/include assets/Icons font/FreeInkFont/include))

LIB_SRCS := \
  $(addprefix $(R)/lib/GfxRenderer/,GfxRenderer.cpp FontCacheManager.cpp BitmapHelpers.cpp Bitmap.cpp ImagePackedWriter.cpp) \
  $(addprefix $(R)/lib/EpdFont/,EpdFont.cpp EpdFontFamily.cpp FontDecompressor.cpp SdCardFont.cpp ComplexShaper.cpp FlashBlobCache.cpp) \
  $(addprefix $(R)/lib/,Memory/BuildScratch.cpp InflateReader/InflateReader.cpp uzlib/src/tinflate.c) \
  $(foreach p,Utf8/*.cpp OtShaper/*.cpp OtShaper/*/*.cpp MiniBidi/*.cpp MiniBidi/*.c ImageOps/src/*.cpp FsHelpers/*.cpp,$(wildcard $(R)/lib/$(p))) \
  $(addprefix $(R)/lib/Epub/Epub/,ParsedText.cpp JustifiedLines.cpp WordStore.cpp CjkBreaks.cpp blocks/TextBlock.cpp) \
  $(wildcard $(R)/lib/Epub/Epub/hyphenation/*.cpp) \
  $(SDK)/ui/FreeInkUI/src/FreeInkUI.cpp $(GEN)/i18n/I18n.cpp $(GEN)/i18n/I18nStrings.cpp

# The screens drawn by main.cpp and what they need.
APP_SRCS := $(addprefix $(R)/src/, \
  components/UITheme.cpp components/UiAppHost.cpp components/themes/BaseTheme.cpp \
  components/themes/lyra/LyraTheme.cpp components/themes/lyra/Lyra3CoversTheme.cpp \
  components/themes/roundedraff/RoundedRaffTheme.cpp \
  activities/UiListActivity.cpp activities/UiTabListActivity.cpp ReaderFontSizes.cpp \
  activities/settings/TextSettingsActivity.cpp activities/settings/TextSettingsPreview.cpp \
  activities/home/StatsMenuActivity.cpp activities/home/ReadingStatsUi.cpp \
  activities/home/ReadingStatsActivity.cpp activities/home/ReadingDayActivity.cpp \
  activities/home/ReadingBooksActivity.cpp activities/home/ReadingBookActivity.cpp \
  activities/flashcards/FlashcardStatsActivity.cpp activities/util/FrontlightPanelActivity.cpp \
  activities/reader/EpubReaderPercentSelectionActivity.cpp \
  sync/ReadingStats.cpp sync/ReadingCalendar.cpp)

HOST_SRCS := $(addprefix $(D),main.cpp host.cpp sample_data.cpp)
OBJS := $(patsubst /%,$(B)/obj/%.o,$(LIB_SRCS) $(APP_SRCS) $(HOST_SRCS))

$(B)/preview: $(OBJS)
	$(CXX) -o $@ $^

$(B)/obj/%.cpp.o: /%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -std=gnu++2a $(FLAGS) -c $< -o $@

$(B)/obj/%.c.o: /%.c
	@mkdir -p $(dir $@)
	$(CC) $(FLAGS) -c $< -o $@

-include $(OBJS:.o=.d)
