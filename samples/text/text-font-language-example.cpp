/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <dali-ui-foundation/dali-ui-foundation.h>
#include <dali/devel-api/adaptor-framework/application.h>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <vector>

using namespace Dali;
using namespace Dali::Ui;

class FontLanguageExample : public ConnectionTracker
{
public:
  explicit FontLanguageExample(Application& application)
  : mApplication(application)
  {
    mApplication.InitSignal().Connect(this, &FontLanguageExample::OnInit);
  }

private:
  static constexpr std::array<const char*, 4> FONT_FAMILIES{
    "SamsungOneUI_400", "SamsungOneUI_500", "SamsungOneUI_600", "SamsungOneUI_700"};

  Label AddLabel(const char* text, float x, float y, float size, float width)
  {
    Label label = Label::New(text);
    label.SetAsyncRendering(false);
    label.SetFontFamily(FONT_FAMILIES[mFontFamilyIndex]);
    label.SetFontSize(size);
    label.SetTextColor(UiColor(0x172033));
    label.SetRequestedX(x);
    label.SetRequestedY(y);
    label.SetRequestedWidth(width);
    label.SetRequestedHeight(80.0f);
    label.SetLanguage("en-US");
    mApplication.GetWindow().Add(label);
    mLabels.push_back(label);
    return label;
  }

  void AddRow(const char* language, const std::array<const char*, 2>& lines, float x, float y)
  {
    AddLabel(*language ? language : "System default", x, y + 12.0f, 18.0f, 145.0f);
    for(const char* line : lines)
    {
      Label label = AddLabel(line, x + 155.0f, y, 30.0f, 410.0f);
      label.SetRequestedHeight(44.0f);
      // An empty language keeps DALi's system-default text language.
      label.SetLanguage(language);
      y += 36.0f;
    }
  }

  void OnInit(Application application)
  {
    Window window = application.GetWindow();
    window.SetPositionSize(PositionSize(0, 0, 1240, 720));
    window.SetBackgroundColor(UiColor(0xFFFFFF));
    window.KeyEventSignal().Connect(this, &FontLanguageExample::OnKeyEvent);

    AddLabel("Multi-Language", 32.0f, 20.0f, 28.0f, 1176.0f);
    mFamilyLabel = AddLabel(FONT_FAMILIES[mFontFamilyIndex], 652.0f, 28.0f, 20.0f, 556.0f);
    AddLabel("Font fallback - same CJK text", 32.0f, 90.0f, 20.0f, 565.0f);
    // These code points show differences among the regional SamsungOneUI faces.
    constexpr std::array<const char*, 2> CJK{
      u8"骨 直 令 返 述 葛 曜 遍",
      u8"海 房 羽 祈 食 雪 言 龜"};
    float y = 145.0f;
    for(const char* language : {"", "ko-KR", "ja-JP", "zh-CN", "zh-HK", "zh-TW"})
    {
      AddRow(language, CJK, 32.0f, y);
      y += 80.0f;
    }

    AddLabel("Cyrillic shaping by language", 652.0f, 90.0f, 20.0f, 565.0f);
    // OpenType 'locl' variants used for Cyrillic shaping:
    // Bulgarian: в, г, д, ж, з, и, й, к, л, п, т, ц, ш, щ, ю
    // Serbian and Macedonian: б, г, д, п, т
    constexpr std::array<const char*, 2> CYRILLIC{
      u8"б в г д ж з и й",
      u8"к л п т ц ш щ ю"};
    y = 145.0f;
    for(const char* language : {"", "ru-RU", "uk-UA", "bg-BG", "sr-RS", "mk-MK"})
    {
      AddRow(language, CYRILLIC, 652.0f, y);
      y += 80.0f;
    }
    AddLabel(u8"← / →  Change font family", 32.0f, 660.0f, 14.0f, 1176.0f);
  }

  void OnKeyEvent(Window, KeyEvent event)
  {
    if(event.GetState() != KeyEvent::DOWN)
    {
      return;
    }
    if(IsKey(event, DALI_KEY_ESCAPE) || IsKey(event, DALI_KEY_BACK))
    {
      mApplication.Quit();
      return;
    }

    if(IsKey(event, DALI_KEY_CURSOR_LEFT))
    {
      mFontFamilyIndex = (mFontFamilyIndex + FONT_FAMILIES.size() - 1u) % FONT_FAMILIES.size();
    }
    else if(IsKey(event, DALI_KEY_CURSOR_RIGHT))
    {
      mFontFamilyIndex = (mFontFamilyIndex + 1u) % FONT_FAMILIES.size();
    }
    else
    {
      return;
    }

    const char* family = FONT_FAMILIES[mFontFamilyIndex];
    for(auto& label : mLabels)
    {
      label.SetFontFamily(family);
    }
    mFamilyLabel.SetText(family);
  }

  Application&       mApplication;
  std::vector<Label> mLabels;
  Label              mFamilyLabel;
  std::size_t        mFontFamilyIndex{0u};
};

int main(int argc, char** argv)
{
  Application         application = Application::New(&argc, &argv);
  FontLanguageExample example(application);
  application.MainLoop();
  return 0;
}
