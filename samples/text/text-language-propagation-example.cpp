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
#include <dali/devel-api/actors/actor-devel.h>
#include <dali/devel-api/adaptor-framework/application.h>
#include <dali/integration-api/debug.h>
#include <dali/integration-api/string-utils.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace Dali;
using namespace Dali::Ui;

namespace
{
constexpr std::array<const char*, 10> PRESETS{
  "ko_KR", "ja_JP", "zh_CN", "zh_TW", "zh_HK", "ru_RU", "sr_RS", "ar_SA", "hi_IN", "en_US"};
constexpr std::array<const char*, 4> FONT_FAMILIES{
  "SamsungOneUI_400", "SamsungOneUI_500", "SamsungOneUI_600", "SamsungOneUI_700"};
constexpr std::array<const char*, 4> TITLES{"A / SYSTEM DEFAULT", "B / EXPLICIT", "C / EXPLICIT", "D / EXPLICIT"};
constexpr std::array<uint32_t, 4>    ACCENTS{0x33766D, 0x3D64B8, 0x966630, 0x91526F};
constexpr std::array<uint32_t, 4>    BACKGROUNDS{0xEDF5F2, 0xEEF2FA, 0xFAF3E9, 0xF8EEF3};

StackLayout AddStack(View parent, const char* name, StackOrientation orientation = StackOrientation::VERTICAL, bool card = false)
{
  auto stack = StackLayout::New(orientation);
  stack.SetName(name);
  stack.SetRequestedWidth(MATCH_PARENT);
  stack.SetRequestedHeight(WRAP_CONTENT);
  stack.SetSpacing(4.0f);
  if(card)
  {
    stack.SetPadding(8.0f, 8.0f, 6.0f, 6.0f);
    stack.SetBackgroundColor(UiColor(0xFFFFFF));
  }
  parent.Add(stack);
  return stack;
}

void FillRemaining(View view)
{
  view.SetLayoutParams(StackLayoutParams::New().SetWeight(1.0f));
}
} // namespace

class LanguagePropagationExample : public ConnectionTracker
{
public:
  explicit LanguagePropagationExample(Application& application)
  : mApplication(application)
  {
    mApplication.InitSignal().Connect(this, &LanguagePropagationExample::OnInit);
  }

private:
  struct Panel
  {
    View        root;
    StackLayout header;
    Label       language;
    std::size_t preset{0u};
  };

  Label AddText(View parent, const char* name, const char* text, float fontSize)
  {
    auto label = Label::New(text);
    label.SetName(name);
    label.SetRequestedWidth(MATCH_PARENT);
    label.SetRequestedHeight(WRAP_CONTENT);
    label.SetAsyncRendering(false);
    label.SetFontFamily(FONT_FAMILIES[mFontFamilyIndex]);
    label.SetFontSize(fontSize);
    label.SetTextColor(UiColor(0x203044));
    label.SetVerticalTextAlignment(Text::Alignment::CENTER);
    parent.Add(label);
    mTypography.emplace_back(label, fontSize);
    return label;
  }

  void AddButton(View parent, const char* name, const char* caption, std::size_t index, int step)
  {
    auto button = InteractiveView::New();
    button.SetName(name);
    button.SetRequestedWidth(48.0f);
    button.SetRequestedHeight(MATCH_PARENT);
    button.SetBackgroundColor(UiColor(ACCENTS[index]));
    auto content = AddStack(button, "ButtonContent");
    content.SetRequestedHeight(MATCH_PARENT);
    auto label = AddText(content, "ButtonCaption", caption, 20.0f);
    FillRemaining(label);
    label.SetHorizontalTextAlignment(Text::Alignment::CENTER);
    label.SetTextColor(UiColor(0xFFFFFF));
    button.ConnectClickedSignal(this, [this, index, step](View, InputEvent)
    {
      mSelectedPanel = index;
      ChangeLanguage(index, step);
      return true;
    });
    parent.Add(button);
  }

  void BuildLanguagePanel(std::size_t index)
  {
    auto& panel = mPanels[index];
    panel.root  = View::New();
    panel.root.SetName(TITLES[index]);
    panel.root.SetProperty(Actor::Property::PIVOT, Pivot::TOP_LEFT);
    panel.root.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::TOP_LEFT);
    panel.root.SetBackgroundColor(UiColor(BACKGROUNDS[index]));

    auto body = AddStack(panel.root, "PanelContent");
    body.SetRequestedHeight(MATCH_PARENT);
    body.SetPadding(12.0f, 12.0f, 10.0f, 10.0f);
    body.SetSpacing(8.0f);
    auto header  = AddStack(body, "Header", StackOrientation::HORIZONTAL);
    panel.header = header;
    auto title   = AddText(header, "Title", TITLES[index], 20.0f);
    title.SetTextColor(UiColor(ACCENTS[index]));
    title.SetPadding(0.0f, 0.0f, 4.0f, 4.0f);
    FillRemaining(title);
    panel.language = AddText(header, "SelectedLanguage", "", 16.0f);
    panel.language.SetRequestedWidth(130.0f);
    panel.language.SetRequestedHeight(MATCH_PARENT);
    panel.language.SetHorizontalTextAlignment(Text::Alignment::CENTER);
    if(index != 0u)
    {
      AddButton(header, "Previous", "<", index, -1);
      AddButton(header, "Next", ">", index, 1);
    }

    auto comparisons = AddStack(body, "Comparisons");
    FillRemaining(comparisons);
    comparisons.SetSpacing(8.0f);
    auto cjk = AddStack(comparisons, "CjkCard", StackOrientation::VERTICAL, true);
    AddText(cjk, "CjkHeading", "CJK / REGIONAL GLYPHS", 13.0f);
    AddText(cjk, "CjkText", u8"骨 直 令 返 述 葛 曜 遍", 32.0f);
    AddText(cjk, "CjkMoreText", u8"海 房 羽 祈 食 雪 言 龜", 32.0f);

    auto lower = AddStack(comparisons, "ScriptComparisons", StackOrientation::HORIZONTAL);
    FillRemaining(lower);
    lower.SetSpacing(8.0f);
    auto cyrillic = AddStack(lower, "CyrillicCard", StackOrientation::VERTICAL, true);
    cyrillic.SetRequestedHeight(MATCH_PARENT);
    FillRemaining(cyrillic);
    AddText(cyrillic, "CyrillicHeading", "CYRILLIC / ru_RU · sr_RS", 13.0f);
    AddText(cyrillic, "CyrillicText", u8"Привет, мир!  бгдпт", 25.0f);
    AddText(cyrillic, "WrapHeading", "MIXED / WRAPPING", 13.0f);
    auto mixed = AddText(cyrillic, "MixedText", u8"DALi UI — 한글 日本語 中文 العربية ABC 123", 19.0f);
    mixed.SetMaximumWidth(340.0f);
    mixed.SetMultiLine(true);
    mixed.SetLineWrapMode(Text::LineWrapMode::WORD);
    mixed.SetTextOverflowMode(Text::OverflowMode::ELLIPSIS);
    mixed.SetVerticalTextAlignment(Text::Alignment::START);
    FillRemaining(mixed);

    auto shaping = AddStack(lower, "ShapingCard", StackOrientation::VERTICAL, true);
    shaping.SetRequestedHeight(MATCH_PARENT);
    FillRemaining(shaping);
    AddText(shaping, "ShapingHeading", "SHAPING / ARABIC + INDIC", 13.0f);
    AddText(shaping, "ArabicText", u8"مرحبا بالعالم 123 ABC", 23.0f);
    AddText(shaping, "IndicText", u8"नमस्ते दुनिया", 24.0f);

    auto footer = AddStack(body, "DirectionComparisons", StackOrientation::HORIZONTAL);
    footer.SetSpacing(8.0f);
    for(unsigned i = 0u; i < 2u; ++i)
    {
      auto column = AddStack(footer, i ? "InheritColumn" : "LocaleColumn");
      FillRemaining(column);
      AddText(column, "DirectionHeading", i ? "INHERIT / ACTOR DIRECTION" : "LOCALE / TEXT LANGUAGE", 13.0f);
      auto text = AddText(column, i ? "InheritText" : "LocaleText", u8"العربية ABC 123", 20.0f);
      text.SetLayoutDirectionMode(i ? Text::LayoutDirectionMode::INHERIT : Text::LayoutDirectionMode::LOCALE);
      text.SetHorizontalTextAlignment(Text::Alignment::START);
      text.SetPadding(7.0f, 21.0f, 2.0f, 2.0f);
      text.SetBackgroundColor(UiColor(0xDCE5EE));
    }
  }

  void OnInit(Application application)
  {
    auto window = application.GetWindow();
    window.SetPositionSize(PositionSize(0, 0, 1920, 1080));
    window.SetBackgroundColor(UiColor(0xD5DFE9));
    mToolbar = View::New();
    mToolbar.SetName("Shortcuts");
    mToolbar.SetProperty(Actor::Property::PIVOT, Pivot::TOP_LEFT);
    mToolbar.SetProperty(Actor::Property::PARENT_ORIGIN, ParentOrigin::TOP_LEFT);
    mToolbar.SetBackgroundColor(UiColor(0xFFFFFF));
    auto toolbar = AddStack(mToolbar, "ShortcutContent");
    toolbar.SetPadding(12.0f, 12.0f, 8.0f, 8.0f);
    mStatus = AddText(toolbar, "CurrentSelection", "", 19.0f);
    AddText(toolbar, "KeyboardShortcuts", "1/2/3/4: font 400/500/600/700  |  B/C/D: select root  |  Left/Right: language  |  F9: inspect  |  Esc: exit", 16.0f);
    window.Add(mToolbar);
    for(std::size_t i = 0u; i < mPanels.size(); ++i)
    {
      BuildLanguagePanel(i);
    }
    const std::array<std::size_t, 4> initial{0u, 1u, 0u, 7u};
    const std::string                system = mPanels[0].root.GetEffectiveLanguage().CStr();
    for(std::size_t i = 1u; i < mPanels.size(); ++i)
    {
      mPanels[i].preset = initial[i];
      if(system.compare(0u, 2u, PRESETS[initial[i]], 2u) == 0)
      {
        mPanels[i].preset = i == 1u ? 3u : i == 2u ? 2u
                                                   : 8u;
      }
      ApplyLanguage(i);
    }
    for(auto& panel : mPanels)
    {
      window.Add(panel.root);
    }
    const auto size = window.GetPositionSize();
    ResizePanels(window, Window::WindowSize(size.width, size.height));
    window.ResizedSignal().Connect(this, &LanguagePropagationExample::ResizePanels);
    window.KeyEventSignal().Connect(this, &LanguagePropagationExample::OnKeyEvent);
    mPanels[0].root.LanguageChangedSignal().Connect(this, [this](Actor actor, StringView)
    {
      mPanels[0].language.SetText(actor.GetEffectiveLanguage().CStr());
    });
    mPanels[0].language.SetText(mPanels[0].root.GetEffectiveLanguage().CStr());
  }

  void ResizePanels(Window, Window::WindowSize size)
  {
    const float fontScale     = std::clamp(std::min(size.GetWidth() / 1920.0f, size.GetHeight() / 1080.0f), 0.8f, 1.0f);
    const float toolbarHeight = 80.0f * fontScale;
    const float width         = size.GetWidth() * 0.5f;
    const float height        = (size.GetHeight() - toolbarHeight) * 0.5f;
    mToolbar.SetRequestedWidth(size.GetWidth());
    mToolbar.SetRequestedHeight(toolbarHeight);
    for(std::size_t i = 0u; i < mPanels.size(); ++i)
    {
      auto root = mPanels[i].root;
      root.SetRequestedX((i % 2u) * width);
      root.SetRequestedY(toolbarHeight + (i / 2u) * height);
      root.SetRequestedWidth(width);
      root.SetRequestedHeight(height);
    }
    // Reflow at the actual panel size. Only typography adapts for smaller windows.
    for(auto& panel : mPanels)
    {
      panel.header.SetRequestedHeight(40.0f * fontScale);
    }
    for(auto& text : mTypography)
    {
      text.first.SetFontSize(text.second * fontScale);
      if(text.first.GetRequestedHeight() != MATCH_PARENT)
      {
        text.first.SetRequestedHeight(text.second * 1.5f * fontScale);
      }
    }
  }

  void ApplyLanguage(std::size_t index)
  {
    if(index == 0u)
    {
      return;
    }
    auto& panel = mPanels[index];
    panel.root.SetLanguage(PRESETS[panel.preset]);
    panel.language.SetText(PRESETS[panel.preset]);
    UpdateStatus();
  }

  void ChangeLanguage(std::size_t index, int step)
  {
    if(index == 0u)
    {
      return;
    }
    auto& panel  = mPanels[index];
    panel.preset = (panel.preset + PRESETS.size() + step) % PRESETS.size();
    ApplyLanguage(index);
  }

  void UpdateStatus()
  {
    const std::string status = std::string("Font: ") + FONT_FAMILIES[mFontFamilyIndex] + "  |  Language target: " + TITLES[mSelectedPanel] + " (" + PRESETS[mPanels[mSelectedPanel].preset] + ")";
    mStatus.SetText(status.c_str());
  }

  void ChangeFont(std::size_t index)
  {
    if(mFontFamilyIndex == index)
    {
      return;
    }
    mFontFamilyIndex = index;
    for(auto& text : mTypography)
    {
      text.first.SetFontFamily(FONT_FAMILIES[index]);
    }
    UpdateStatus();
  }

  void InspectLanguage()
  {
    // F9 only: inspect a few existing actors without changing the tree.
    for(auto& panel : mPanels)
    {
      const auto effective = panel.root.GetEffectiveLanguage();
      const auto inherited = DevelActor::GetInheritedLanguage(panel.root);
      bool       pass      = true;
      for(const char* name : {"Header", "CjkText", "CyrillicText"})
      {
        auto actor = panel.root.FindChildByName(name);
        pass       = pass && actor.GetLanguage().Empty() && actor.GetEffectiveLanguage() == effective && DevelActor::GetInheritedLanguage(actor) == inherited;
      }
      const auto source = Dali::Integration::ToStdString(inherited);
      DALI_LOG_RELEASE_INFO("[LanguagePropagation] %s effective='%s' inherited='%s' sampled actors=%s\n", panel.root.GetName().CStr(), effective.CStr(), source.c_str(), pass ? "PASS" : "CHECK");
    }
  }

  void OnKeyEvent(Window, KeyEvent event)
  {
    if(event.GetState() != KeyEvent::DOWN)
    {
      return;
    }
    const auto key = event.GetKeyName();
    if(IsKey(event, DALI_KEY_ESCAPE) || IsKey(event, DALI_KEY_BACK))
    {
      mApplication.Quit();
    }
    else if(key == "1" || key == "2" || key == "3" || key == "4")
    {
      ChangeFont(key == "1" ? 0u : key == "2" ? 1u
                                 : key == "3" ? 2u
                                              : 3u);
    }
    else if(key == "b" || key == "B" || key == "c" || key == "C" || key == "d" || key == "D")
    {
      mSelectedPanel = (key == "b" || key == "B") ? 1u : (key == "c" || key == "C") ? 2u
                                                                                  : 3u;
      UpdateStatus();
    }
    else if(IsKey(event, DALI_KEY_CURSOR_LEFT) || key == "Prior" || key == "Page_Up")
    {
      ChangeLanguage(mSelectedPanel, -1);
    }
    else if(IsKey(event, DALI_KEY_CURSOR_RIGHT) || key == "Next" || key == "Page_Down")
    {
      ChangeLanguage(mSelectedPanel, 1);
    }
    else if(key == "F9")
    {
      InspectLanguage();
    }
  }

  Application&                         mApplication;
  View                                 mToolbar;
  Label                                mStatus;
  std::array<Panel, 4>                 mPanels;
  std::vector<std::pair<Label, float>> mTypography;
  std::size_t                          mSelectedPanel{1u};
  std::size_t                          mFontFamilyIndex{0u};
};

int main(int argc, char** argv)
{
  Application application = Application::New(&argc, &argv);
  UiConfig::New().Apply();
  LanguagePropagationExample example(application);
  application.MainLoop();
  return 0;
}
