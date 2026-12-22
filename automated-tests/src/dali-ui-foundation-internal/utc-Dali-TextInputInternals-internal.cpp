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

#include <dali-ui-foundation/integration-api/text/text-anchor-control-interface.h>
#include <dali-ui-foundation/internal/text/async-text/async-text-manager-impl.h>
#include <dali-ui-foundation/internal/text/async-text/text-loading-task.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-impl-model-updater.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-impl.h>
#include <dali-ui-foundation/internal/text/controller/text-controller.h>
#include <dali-ui-foundation/internal/text/decorator/text-decorator.h>
#include <dali-ui-foundation/internal/text/hidden-text.h>
#include <dali-ui-foundation/internal/text/input-filter-processor.h>
#include <dali-ui-foundation/internal/text/rendering/text-typesetter.h>
#include <dali-ui-foundation/internal/text/rendering/view-model.h>
#include <dali-ui-foundation/internal/text/segmentation.h>
#include <dali-ui-foundation/public-api/text/styled-text/image-span.h>
#include <dali-ui-foundation/public-api/text/styled-text/styled-text-builder.h>
#include <dali-ui-foundation/public-api/text/styled-text/underline-span.h>
#include <dali-ui-test-suite-utils.h>
#include <dali-ui/ui-async-task-manager.h>
#include <dali-ui/ui-text-abstraction.h>
#include <dali.h>
#include <dali/integration-api/adaptor-framework/input-method-context-integ.h>
#include <dali/integration-api/debug.h>
#include <cstdint>
#include <initializer_list>
#include <vector>

using namespace Dali;
using namespace Dali::Ui;
namespace Dali::Integration::InputMethodContext
{
std::vector<PreeditAttributeData> gTestPreeditStyles;

void GetPreeditStyle(Dali::InputMethodContext, PreEditAttributeDataContainer& attrs)
{
  for(const auto& attribute : gTestPreeditStyles)
  {
    attrs.PushBack(attribute);
  }
}
} // namespace Dali::Integration::InputMethodContext

namespace
{
namespace TestIme = Dali::Integration::InputMethodContext;

class ScopedPreeditStyles
{
public:
  explicit ScopedPreeditStyles(std::initializer_list<TestIme::PreeditStyle> styles, unsigned int length = 1u)
  {
    for(auto style : styles)
    {
      TestIme::PreeditAttributeData attribute{};
      attribute.preeditType = style;
      attribute.startIndex  = 0u;
      attribute.endIndex    = length;
      mPrevious.push_back(attribute);
    }
    mPrevious.swap(TestIme::gTestPreeditStyles);
  }

  ~ScopedPreeditStyles()
  {
    mPrevious.swap(TestIme::gTestPreeditStyles);
  }

  ScopedPreeditStyles(const ScopedPreeditStyles&)            = delete;
  ScopedPreeditStyles& operator=(const ScopedPreeditStyles&) = delete;

private:
  std::vector<TestIme::PreeditAttributeData> mPrevious;
};

/**
 * @brief Creates a focused controller with an initial layout for editing.
 * @param[in] context The test input method context.
 * @param[in] text The initial text.
 * @param[in] size The size used for layout.
 * @param[in] multiLine Whether to use the editor layout.
 * @return The initialized controller.
 */
Text::ControllerPtr NewInputController(InputMethodContext& context, const std::string& text, const Size& size,
                                       bool multiLine = false)
{
  auto controller = Text::Controller::New();
  auto decorator  = Text::Decorator::New(*controller, *controller);
  controller->EnableTextInput(decorator, context);
  controller->SetMultiLineEnabled(multiLine);
  controller->SetText(text);
  controller->KeyboardFocusGainEvent();
  controller->Relayout(size);
  return controller;
}

struct HiddenTextObserver : public Text::HiddenText::Observer
{
  void DisplayTimeExpired() override
  {
    ++expirationCount;
  }

  int expirationCount{0};
};

void CheckCharacters(const Vector<Text::Character>& actual, const char* expected)
{
  for(std::size_t index = 0u; expected[index] != '\0'; ++index)
  {
    DALI_TEST_EQUALS(actual[index], static_cast<Text::Character>(expected[index]), TEST_LOCATION);
  }
}
} // namespace

void utc_dali_text_input_internals_internal_startup(void)
{
  test_return_value = TET_UNDEF;
}

void utc_dali_text_input_internals_internal_cleanup(void)
{
  test_return_value = TET_PASS;
}

int UtcDaliTextInputLanguageRefreshesGeometryP(void)
{
  UiTestApplication  application;
  auto               controller = Text::Controller::New();
  auto               decorator  = Text::Decorator::New(*controller, *controller);
  InputMethodContext context;
  controller->EnableTextInput(decorator, context);
  controller->SetText("editable text");
  controller->Relayout(Size(240.f, 60.f));
  controller->KeyboardFocusGainEvent();
  controller->SetPrimaryCursorPosition(5u, true);
  controller->Relayout(Size(240.f, 60.f));
  auto&      impl  = Text::Controller::Impl::GetImplementation(*controller);
  const auto state = impl.mEventData->mState;
  DALI_TEST_CHECK(controller->SetTextLanguage("ko-KR"));
  auto result = controller->Relayout(Size(240.f, 60.f));
  DALI_TEST_CHECK((result & Text::Controller::DECORATOR_UPDATED) != 0u);
  DALI_TEST_EQUALS(impl.mEventData->mPrimaryCursorPosition, 5u, TEST_LOCATION);
  DALI_TEST_EQUALS(impl.mEventData->mState, state, TEST_LOCATION);
  Text::CursorInfo cursor;
  impl.GetCursorPosition(5u, cursor);
  DALI_TEST_EQUALS(decorator->GetPosition(Text::PRIMARY_CURSOR), cursor.primaryPosition + impl.mModel->mScrollPosition, TEST_LOCATION);
  controller->SelectText(1u, 4u);
  controller->Relayout(Size(240.f, 60.f));
  const auto selection = controller->GetSelectionIndexes();
  DALI_TEST_CHECK(controller->SetTextLanguage("ja-JP"));
  result = controller->Relayout(Size(240.f, 60.f));
  DALI_TEST_CHECK((result & Text::Controller::DECORATOR_UPDATED) != 0u);
  DALI_TEST_CHECK(controller->GetSelectionIndexes() == selection);
  DALI_TEST_EQUALS(impl.mEventData->mState, Text::EventData::SELECTING, TEST_LOCATION);
  DALI_TEST_CHECK(!controller->SetTextLanguage("JA_jp.UTF-8"));
  DALI_TEST_EQUALS(controller->Relayout(Size(240.f, 60.f)), Text::Controller::NONE_UPDATED, TEST_LOCATION);
  impl.ChangeState(Text::EventData::GRAB_HANDLE_PANNING);
  DALI_TEST_CHECK(controller->SetTextLanguage("ko-KR"));
  DALI_TEST_CHECK(impl.mEventData->mUpdateCursorPosition);
  DALI_TEST_CHECK(impl.mEventData->mUpdateGrabHandlePosition);
  DALI_TEST_CHECK(impl.mEventData->mUpdateCursorHookPosition);
  controller->Relayout(Size(240.f, 60.f));
  DALI_TEST_EQUALS(impl.mEventData->mState, Text::EventData::GRAB_HANDLE_PANNING, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputEmptyCommitEndsPreeditP(void)
{
  UiTestApplication  application;
  auto               controller = Text::Controller::New();
  auto               decorator  = Text::Decorator::New(*controller, *controller);
  InputMethodContext context;
  controller->EnableTextInput(decorator, context);
  controller->SetText("AB");
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(240.f, 60.f));
  controller->SetPrimaryCursorPosition(1u, true);
  namespace InputMethod = Dali::Integration::InputMethodContext;
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::PRE_EDIT, "x", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  controller->SetTextLanguage("ja-JP");
  controller->Relayout(Size(240.f, 60.f));
  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_CHECK(impl.mEventData->mPreEditFlag);
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::COMMIT, "", 0, 0));
  controller->Relayout(Size(240.f, 60.f));
  DALI_TEST_CHECK(!impl.mEventData->mPreEditFlag);
  controller->SelectText(0u, 1u);
  controller->Relayout(Size(240.f, 60.f));
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::PRE_EDIT, "y", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::COMMIT, "z", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("zB"), TEST_LOCATION);
  Text::InputFilter filter;
  filter.SetAllowPattern("[0-9]");
  controller->SetInputFilter(filter);
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::PRE_EDIT, "1", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::COMMIT, "abc", 0, 3));
  controller->Relayout(Size(240.f, 60.f));
  DALI_TEST_CHECK(!impl.mEventData->mPreEditFlag);
  DALI_TEST_EQUALS(impl.mEventData->mPreEditStartPosition, 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(impl.mEventData->mPreEditLength, 0u, TEST_LOCATION);
  controller->SetMaximumNumberOfCharacters(2u);
  controller->OnInputMethodContextEvent(context, InputMethod::EventData(InputMethod::COMMIT, "3", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  text.clear();
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("zB"), TEST_LOCATION);
  DALI_TEST_CHECK(!impl.mEventData->mPreEditFlag);
  END_TEST;
}

int UtcDaliHiddenTextModeAndRevealMatrixP(void)
{
  UiTestApplication application;
  HiddenTextObserver observer;
  Text::HiddenText hidden(&observer);
  Vector<Text::Character> source;
  source.PushBack('a');
  source.PushBack('b');
  source.PushBack('c');
  source.PushBack('d');
  Vector<Text::Character> output;

  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "abcd");
  DALI_TEST_EQUALS(hidden.GetPasswordMode(), Text::PasswordMode::NONE, TEST_LOCATION);

  hidden.HideAll();
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "****");
  DALI_TEST_EQUALS(hidden.GetMode(), Text::HiddenText::Mode::HIDE_ALL, TEST_LOCATION);

  hidden.HideFirstCharacters(2u);
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "**cd");
  DALI_TEST_EQUALS(hidden.GetSubstituteCount(), 2u, TEST_LOCATION);

  hidden.ShowFirstCharacters(2u);
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "ab**");
  DALI_TEST_EQUALS(hidden.GetPasswordMode(), Text::PasswordMode::NONE, TEST_LOCATION);

  hidden.SetPasswordMaskCharacter('#');
  DALI_TEST_EQUALS(hidden.GetPasswordMaskCharacter(), static_cast<uint32_t>('#'), TEST_LOCATION);
  hidden.SetPasswordMode(Text::PasswordMode::HIDE_ALL);
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "####");

  hidden.SetPasswordMode(Text::PasswordMode::REVEAL_LAST_CHARACTER);
  hidden.SetPasswordRevealDuration(1000);
  DALI_TEST_EQUALS(hidden.GetPasswordRevealDuration(), 1000, TEST_LOCATION);
  hidden.InitPreviousTextCount();
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "###d");
  DALI_TEST_CHECK(!hidden.OnTick());
  DALI_TEST_EQUALS(observer.expirationCount, 1, TEST_LOCATION);
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "####");

  hidden.InitPreviousTextCount();
  hidden.Substitute(source, output, 0u);
  CheckCharacters(output, "####");

  hidden.ClearHiddenText();
  hidden.Substitute(source, output, 4u);
  CheckCharacters(output, "abcd");
  END_TEST;
}

int UtcDaliInputFilterProcessorAllowDenyMatrixP(void)
{
  Text::InputFilterProcessor filter;
  std::string text("a1b2");
  DALI_TEST_CHECK(filter.IsAllowed("a"));
  DALI_TEST_CHECK(!filter.IsDenied("a"));
  DALI_TEST_CHECK(!filter.ApplyAllowPattern(text));
  DALI_TEST_CHECK(!filter.ApplyDenyPattern(text));

  filter.SetAllowPattern("[0-9]");
  DALI_TEST_EQUALS(filter.GetAllowPattern(), std::string("[0-9]"), TEST_LOCATION);
  DALI_TEST_CHECK(filter.IsAllowed("7"));
  DALI_TEST_CHECK(!filter.IsAllowed("a"));
  DALI_TEST_CHECK(filter.ApplyAllowPattern(text));
  DALI_TEST_EQUALS(text, std::string("12"), TEST_LOCATION);
  DALI_TEST_CHECK(!filter.ApplyAllowPattern(text));

  filter.SetDenyPattern("[5-9]");
  DALI_TEST_EQUALS(filter.GetDenyPattern(), std::string("[5-9]"), TEST_LOCATION);
  DALI_TEST_CHECK(filter.IsDenied("7"));
  DALI_TEST_CHECK(!filter.IsDenied("2"));
  text = "12573";
  DALI_TEST_CHECK(filter.ApplyDenyPattern(text));
  DALI_TEST_EQUALS(text, std::string("123"), TEST_LOCATION);
  DALI_TEST_CHECK(!filter.ApplyDenyPattern(text));
  END_TEST;
}

int UtcDaliTextSegmentationFullAndPartialUpdatesP(void)
{
  UiTestApplication application;
  auto segmentation = TextAbstraction::Segmentation::New();
  Vector<Text::Character> text;
  Vector<Text::LineBreakInfo> lines;
  Vector<Text::WordBreakInfo> words;

  Text::SetLineBreakInfo(segmentation, text, 0u, 0u, lines);
  Text::SetWordBreakInfo(segmentation, text, 0u, 0u, words);
  DALI_TEST_EQUALS(lines.Count(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(words.Count(), 0u, TEST_LOCATION);

  text.PushBack('a');
  text.PushBack(' ');
  text.PushBack('b');
  text.PushBack('\n');
  text.PushBack('c');
  Text::SetLineBreakInfo(segmentation, text, 0u, 5u, lines);
  Text::SetWordBreakInfo(segmentation, text, 0u, 5u, words);
  DALI_TEST_EQUALS(lines.Count(), 5u, TEST_LOCATION);
  DALI_TEST_EQUALS(words.Count(), 5u, TEST_LOCATION);

  Text::SetLineBreakInfo(segmentation, text, 1u, 2u, lines);
  Text::SetWordBreakInfo(segmentation, text, 1u, 2u, words);
  DALI_TEST_EQUALS(lines.Count(), 5u, TEST_LOCATION);
  DALI_TEST_EQUALS(words.Count(), 5u, TEST_LOCATION);
#if defined(DEBUG_ENABLED)
  Debug::Filter::SetGlobalLogLevel(Debug::Verbose);
  Text::SetLineBreakInfo(segmentation, text, 0u, 5u, lines);
  Text::SetWordBreakInfo(segmentation, text, 0u, 5u, words);
  Debug::Filter::SetGlobalLogLevel(Debug::NoLogging);
  DALI_TEST_EQUALS(words.Count(), 5u, TEST_LOCATION);
#endif
  END_TEST;
}

int UtcDaliTextControllerLayoutAndHiddenOptionsP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  controller->SetText("alpha beta\ngamma delta");
  controller->SetFontSizeScale(1.25f);
  DALI_TEST_EQUALS(controller->GetFontSizeScale(), 1.25f, 0.001f, TEST_LOCATION);

  DALI_TEST_CHECK(controller->SetDefaultLineSpacing(3.0f));
  DALI_TEST_CHECK(!controller->SetDefaultLineSpacing(3.0f));
  DALI_TEST_EQUALS(controller->GetDefaultLineSpacing(), 3.0f, 0.001f, TEST_LOCATION);
  controller->SetRemoveFrontInset(true);
  controller->SetRemoveBackInset(true);
  controller->SetCursorInsetEnabled(false);
  DALI_TEST_CHECK(controller->IsRemoveFrontInset());
  DALI_TEST_CHECK(controller->IsRemoveBackInset());
  DALI_TEST_CHECK(!controller->IsCursorInsetEnabled());

  controller->SetDisabledColorOpacity(0.4f);
  DALI_TEST_EQUALS(controller->GetDisabledColorOpacity(), 0.4f, 0.001f, TEST_LOCATION);
  controller->SetUserInteractionEnabled(false);
  DALI_TEST_CHECK(!controller->IsUserInteractionEnabled());
  controller->SetUserInteractionEnabled(true);
  DALI_TEST_CHECK(controller->IsUserInteractionEnabled());

  const Size layoutSize(240.0f, 100.0f);
  controller->Relayout(layoutSize);
  Vector2 targetSize;
  static_cast<Text::Decorator::ControllerInterface&>(*controller).GetTargetSize(targetSize);
  DALI_TEST_EQUALS(targetSize, Vector2(240.0f, 100.0f), TEST_LOCATION);
  DALI_TEST_CHECK(controller->GetLineBoundingRectangle(0u).height > 0.0f);
  DALI_TEST_EQUALS(controller->GetLineBoundingRectangle(99u).height, 0.0f, 0.001f, TEST_LOCATION);
  DALI_TEST_CHECK(controller->GetDefaultFontLineHeight() > 0.0f);
  DALI_TEST_CHECK(controller->GetDefaultLineBoxHeight() > 0.0f);
  float scrollPosition = 0.0f;
  float controlHeight = 0.0f;
  float layoutHeight = 0.0f;
  DALI_TEST_CHECK(!controller->GetTextScrollInfo(scrollPosition, controlHeight, layoutHeight));
  DALI_TEST_EQUALS(controlHeight, 100.0f, 0.001f, TEST_LOCATION);
  DALI_TEST_CHECK(layoutHeight > 0.0f);

  controller->HideFirstCharacters(2u);
  DALI_TEST_EQUALS(controller->GetHiddenTextMode(), Text::HiddenText::Mode::HIDE_COUNT, TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetHiddenTextSubstituteCount(), 2u, TEST_LOCATION);
  controller->ShowFirstCharacters(3u);
  DALI_TEST_EQUALS(controller->GetHiddenTextSubstituteCount(), 3u, TEST_LOCATION);
  controller->HideAllText();
  DALI_TEST_EQUALS(controller->GetHiddenTextMode(), Text::HiddenText::Mode::HIDE_ALL, TEST_LOCATION);
  controller->ClearHiddenText();
  DALI_TEST_EQUALS(controller->GetHiddenTextMode(), Text::HiddenText::Mode::NONE, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextViewModelDelegationP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  controller->SetText("Latin אבג second line");
  controller->Relayout(Size(260.0f, 100.0f));
  auto& impl = Text::Controller::Impl::GetImplementation(*controller.Get());
  Text::TypesetterPtr typesetter = Text::Typesetter::New(impl.mModel.Get());
  Text::ViewModel* view = typesetter->GetViewModel();
  DALI_TEST_CHECK(view != nullptr);
  DALI_TEST_EQUALS(view->GetControlSize(), impl.mModel->GetControlSize(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetScrollPosition(), impl.mModel->GetScrollPosition(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetNumberOfScripts(), impl.mModel->GetNumberOfScripts(), TEST_LOCATION);
  DALI_TEST_CHECK(view->GetScriptRuns() == impl.mModel->GetScriptRuns());
  DALI_TEST_EQUALS(view->GetFontRuns().Count(), impl.mModel->GetFontRuns().Count(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetFontDescriptionRuns().Count(), impl.mModel->GetFontDescriptionRuns().Count(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetNumberOfBoundedParagraphRuns(), impl.mModel->GetNumberOfBoundedParagraphRuns(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetBoundedParagraphRuns().Count(), impl.mModel->GetBoundedParagraphRuns().Count(), TEST_LOCATION);
  DALI_TEST_EQUALS(view->GetNumberOfCharacterSpacingGlyphRuns(), impl.mModel->GetNumberOfCharacterSpacingGlyphRuns(), TEST_LOCATION);
  DALI_TEST_CHECK(!view->GetCharacterDirection(1000u));
  END_TEST;
}

int UtcDaliTextControllerSelectionHandleEventsP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetSelectionEnabled(true);
  controller->SetText("alpha beta gamma delta");
  controller->Relayout(Size(280.0f, 60.0f));
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(280.0f, 60.0f));

  controller->SelectEvent(30.0f, 20.0f, Text::ALL);
  controller->Relayout(Size(280.0f, 60.0f));
  const auto selection = controller->GetTextSelectionRange();
  DALI_TEST_CHECK(selection.second > selection.first);

  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::LEFT_SELECTION_HANDLE, Text::HANDLE_PRESSED, 25.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::LEFT_SELECTION_HANDLE, Text::HANDLE_SCROLLING, 35.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::LEFT_SELECTION_HANDLE, Text::HANDLE_RELEASED, 35.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));

  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::RIGHT_SELECTION_HANDLE, Text::HANDLE_PRESSED, 140.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::RIGHT_SELECTION_HANDLE, Text::HANDLE_SCROLLING, 125.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::RIGHT_SELECTION_HANDLE, Text::HANDLE_STOP_SCROLLING, 125.0f, 20.0f);
  controller->Relayout(Size(280.0f, 60.0f));
  DALI_TEST_CHECK(controller->GetTextSelectionRange().second <= 22u);
  END_TEST;
}

int UtcDaliTextControllerGrabHandleEventsP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetText("editable content");
  controller->Relayout(Size(240.0f, 60.0f));
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(240.0f, 60.0f));

  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::GRAB_HANDLE, Text::HANDLE_PRESSED, 20.0f, 20.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::GRAB_HANDLE, Text::HANDLE_SCROLLING, 80.0f, 20.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(Text::GRAB_HANDLE, Text::HANDLE_RELEASED, 80.0f, 20.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_CHECK(controller->GetCursorPosition() <= 16u);
  END_TEST;
}

int UtcDaliTextControllerInputPropertiesWithAndWithoutEditorP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  controller->SetInputLineSpacing(4.0f);
  controller->SetInputModePassword(true);
  controller->SetInputShadowProperties("shadow");
  controller->SetInputUnderlineProperties("underline");
  controller->SetInputEmbossProperties("emboss");
  controller->SetInputOutlineProperties("outline");
  DALI_TEST_EQUALS(controller->GetInputLineSpacing(), 0.0f, TEST_LOCATION);
  DALI_TEST_CHECK(!controller->IsInputModePassword());
  DALI_TEST_EQUALS(controller->GetInputShadowProperties(), std::string(), TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetInputUnderlineProperties(), std::string(), TEST_LOCATION);

  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetInputLineSpacing(4.0f);
  controller->SetInputModePassword(true);
  controller->SetInputShadowProperties("shadow");
  controller->SetInputUnderlineProperties("underline");
  controller->SetInputEmbossProperties("emboss");
  controller->SetInputOutlineProperties("outline");
  DALI_TEST_EQUALS(controller->GetInputLineSpacing(), 4.0f, TEST_LOCATION);
  DALI_TEST_CHECK(controller->IsInputModePassword());
  DALI_TEST_EQUALS(controller->GetInputShadowProperties(), std::string("shadow"), TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetInputUnderlineProperties(), std::string("underline"), TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetInputEmbossProperties(), std::string("emboss"), TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetInputOutlineProperties(), std::string("outline"), TEST_LOCATION);
  controller->SetInputModePassword(false);
  DALI_TEST_CHECK(!controller->IsInputModePassword());
  END_TEST;
}

int UtcDaliTextControllerPreeditStyleModelUpdateP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetText("preedit");
  controller->Relayout(Size(240.0f, 60.0f));

  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_CHECK(impl.mEventData);
  controller->SetText("preedit!");
  impl.mEventData->mPreEditFlag = true;
  impl.mEventData->mPreEditLength = 8u;
  impl.mEventData->mPreEditStyleLength    = 8u;
  impl.mEventData->mPrimaryCursorPosition = 8u;
  ScopedPreeditStyles attributes({TestIme::PreeditStyle::UNDERLINE,
                                  TestIme::PreeditStyle::REVERSE,
                                  TestIme::PreeditStyle::HIGHLIGHT,
                                  TestIme::PreeditStyle::CUSTOM_PLATFORM_STYLE_1,
                                  TestIme::PreeditStyle::CUSTOM_PLATFORM_STYLE_2,
                                  TestIme::PreeditStyle::CUSTOM_PLATFORM_STYLE_3,
                                  TestIme::PreeditStyle::CUSTOM_PLATFORM_STYLE_4});
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_CHECK(impl.mModel->mVisualModel->mUnderlineRuns.Count() >= 1u);
  DALI_TEST_CHECK(impl.mModel->mLogicalModel->mBackgroundColorRuns.Count() >= 1u);
  END_TEST;
}

int UtcDaliTextControllerInputColorAcrossSelectionP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetText("color");
  controller->Relayout(Size(240.0f, 60.0f));

  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  impl.mEventData->mState = Text::EventData::SELECTING;
  impl.mEventData->mLeftSelectionPosition = 4u;
  impl.mEventData->mRightSelectionPosition = 1u;
  const Vector4 firstColor(1.0f, 0.0f, 0.0f, 1.0f);
  controller->SetInputColor(firstColor);
  DALI_TEST_EQUALS(controller->GetInputColor(), firstColor, TEST_LOCATION);
  auto& runs = impl.mModel->mLogicalModel->mColorRuns;
  DALI_TEST_CHECK(!runs.Empty());
  DALI_TEST_EQUALS(runs.Back().characterRun.characterIndex, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(runs.Back().characterRun.numberOfCharacters, 3u, TEST_LOCATION);

  impl.mEventData->mLeftSelectionPosition = 1u;
  impl.mEventData->mRightSelectionPosition = 4u;
  const Vector4 secondColor(0.0f, 0.0f, 1.0f, 1.0f);
  controller->SetInputColor(secondColor);
  DALI_TEST_EQUALS(controller->GetInputColor(), secondColor, TEST_LOCATION);
  DALI_TEST_EQUALS(runs.Back().color, secondColor, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextControllerRejectsStaleIncrementalRangeP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  controller->SetText("short");
  controller->Relayout(Size(240.0f, 60.0f));

  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  impl.mTextUpdateInfo.mFullRelayoutNeeded = false;
  impl.mTextUpdateInfo.mCharacterIndex = 5u;
  impl.mTextUpdateInfo.mNumberOfCharactersToAdd = 100u;
  impl.mTextUpdateInfo.mNumberOfCharactersToRemove = 0u;
  impl.mOperationsPending = Text::Controller::GET_LINE_BREAKS;
  DALI_TEST_CHECK(!Text::ControllerImplModelUpdater::Update(impl, Text::Controller::GET_LINE_BREAKS));
  END_TEST;
}

int UtcDaliAsyncTextManagerDestroyedWaitingObserverP(void)
{
  struct Observer : Dali::Ui::TextLoadObserver
  {
    void LoadComplete(bool, const TextInformation&) override
    {
      ++completionCount;
    }
    uint32_t completionCount{0u};
  };

  UiTestApplication application;
  Text::AsyncTextManager handle = Text::AsyncTextManager::Get();
  auto& manager = Text::GetImplementation(handle);
  Test::AsyncTaskManager::GrabNotifyToReady();
  std::vector<uint32_t> runningTasks;
  auto makeParameters = []()
  {
    Text::AsyncTextParameters parameters;
    parameters.text = std::string(30000u, 'A');
    parameters.fontSize = 16.0f;
    parameters.textWidth = 200.0f;
    parameters.textHeight = 40.0f;
    parameters.originWidth = 200.0f;
    parameters.originHeight = 40.0f;
    parameters.maxTextureSize = 4096u;
    parameters.requestType = Dali::Ui::Integration::Text::Async::RENDER_FIXED_SIZE;
    return parameters;
  };
  for(uint32_t index = 0u; index < 4u; ++index)
  {
    runningTasks.push_back(manager.RequestLoad(makeParameters(), nullptr));
  }
  auto* observer = new Observer;
  const uint32_t waitingTask = manager.RequestLoad(makeParameters(), observer);
  delete observer;
  manager.RequestCancel(waitingTask);
  for(uint32_t taskId : runningTasks)
  {
    manager.RequestCancel(taskId);
  }
  Test::AsyncTaskManager::UngrabNotifyToReady();
  DALI_TEST_EQUALS(runningTasks.size(), 4u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliAsyncTextManagerWithoutAdaptorQueuesP(void)
{
  struct Observer : Dali::Ui::TextLoadObserver
  {
    void LoadComplete(bool, const TextInformation&) override
    {
      ++completionCount;
    }
    uint32_t completionCount{0u};
  };

  Text::AsyncTextManager    handle(Text::Internal::AsyncTextManager::NewForBaseHandle());
  UiTestApplication application;
  auto& manager = Text::GetImplementation(handle);
  Text::AsyncTextParameters parameters;
  parameters.text = "No loader is available";
  auto* observer = new Observer;
  const uint32_t cancelledTask = manager.RequestLoad(Text::AsyncTextParameters(parameters), observer);
  const uint32_t destroyedTask = manager.RequestLoad(std::move(parameters), observer);
  DALI_TEST_CHECK(cancelledTask != destroyedTask);
  manager.RequestCancel(cancelledTask);
  delete observer;
  manager.RequestCancel(destroyedTask);
  Dali::Ui::Internal::TextLoadingTaskPtr emptyTask(
    Dali::Ui::Internal::TextLoadingTask::New(0u, Text::AsyncTextParameters{}, nullptr));
  manager.LoadComplete(emptyTask);
  END_TEST;
}

int UtcDaliTextControllerKeyEventMatrixP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetMultiLineEnabled(true);
  controller->SetSelectionEnabled(true);
  controller->SetText("alpha beta gamma delta epsilon");
  controller->Relayout(Size(100.0f, 180.0f));
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(100.0f, 180.0f));
  Text::Controller::Impl& impl = Text::Controller::Impl::GetImplementation(*controller.Get());

  auto sendKey = [&](const char* name, int32_t code, int32_t modifiers,
                     const char* text, Dali::KeyEvent::State state = Dali::KeyEvent::DOWN)
  {
    Dali::KeyEvent event = Dali::KeyEvent::New();
    event.SetKeyName(name);
    event.SetLogicalKey(name);
    event.SetKeyString(text);
    event.SetKeyCode(code);
    event.SetKeyModifier(modifiers);
    event.SetState(state);
    const bool handled = controller->KeyEvent(event);
    controller->Relayout(Size(100.0f, 180.0f));
    return handled;
  };

  DALI_TEST_CHECK(!sendKey("", 0, 0, ""));
  DALI_TEST_CHECK(!sendKey("Escape", Dali::DALI_KEY_ESCAPE, 0, ""));
  DALI_TEST_CHECK(!sendKey("Back", Dali::DALI_KEY_BACK, 0, ""));
  DALI_TEST_CHECK(!sendKey("Control_L", Dali::DALI_KEY_CONTROL_LEFT, 0, ""));
  DALI_TEST_CHECK(!sendKey("Shift_L", Dali::DALI_KEY_SHIFT_LEFT, 0, ""));
  DALI_TEST_CHECK(!sendKey("Volume_Up", Dali::DALI_KEY_VOLUME_UP, 0, ""));

  impl.mEventData->mPrimaryCursorPosition = 0u;
  DALI_TEST_CHECK(!sendKey("Left", Dali::DALI_KEY_CURSOR_LEFT, 0, ""));
  impl.mEventData->mPrimaryCursorPosition = 5u;
  DALI_TEST_CHECK(sendKey("Right", Dali::DALI_KEY_CURSOR_RIGHT, 0, ""));
  DALI_TEST_CHECK(sendKey("Left", Dali::DALI_KEY_CURSOR_LEFT, Dali::KeyEvent::SHIFT, ""));
  impl.mEventData->mPrimaryCursorPosition = impl.mTextUpdateInfo.mPreviousNumberOfCharacters;
  DALI_TEST_CHECK(!sendKey("Right", Dali::DALI_KEY_CURSOR_RIGHT, 0, ""));
  impl.mEventData->mPrimaryCursorPosition = 4u;
  sendKey("Down", Dali::DALI_KEY_CURSOR_DOWN, 0, "");
  sendKey("Up", Dali::DALI_KEY_CURSOR_UP, 0, "");

  controller->SelectEvent(0.0f, 0.0f, Text::ALL);
  controller->Relayout(Size(100.0f, 180.0f));
  DALI_TEST_CHECK(sendKey("a", 65, Dali::KeyEvent::CTRL, ""));
  DALI_TEST_CHECK(!sendKey("q", 81, Dali::KeyEvent::CTRL, ""));

  controller->SetText("alpha beta");
  controller->Relayout(Size(200.0f, 60.0f));
  impl.mEventData->mPrimaryCursorPosition = 5u;
  sendKey("BackSpace", Dali::DALI_KEY_BACKSPACE, 0, "");
  sendKey("Delete", Dali::DALI_KEY_DELETE, 0, "");
  DALI_TEST_CHECK(sendKey("z", 122, 0, "z"));
  sendKey("Home", Dali::DALI_KEY_HOME, 0, "");
  controller->KeyboardFocusGainEvent();
  sendKey("Back", Dali::DALI_KEY_BACK, 0, "", Dali::KeyEvent::UP);
  END_TEST;
}

int UtcDaliTextControllerFocusFilterAndImeMatrixP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetSelectionEnabled(true);
  controller->SetMultiLineEnabled(true);
  controller->SetText("first second third");
  controller->Relayout(Size(220.0f, 100.0f));
  auto& impl = Text::Controller::Impl::GetImplementation(*controller);

  impl.mEventData->mState = Text::EventData::TEXT_PANNING;
  impl.mEventData->mPreviousState = Text::EventData::INTERRUPTED;
  controller->KeyboardFocusGainEvent();
  DALI_TEST_EQUALS(impl.mEventData->mPreviousState, Text::EventData::EDITING, TEST_LOCATION);
  impl.mEventData->mState = Text::EventData::SELECTING;
  impl.mEventData->mLeftSelectionPosition = 1u;
  impl.mEventData->mRightSelectionPosition = 5u;
  impl.mEventData->mPrimaryCursorPosition = 3u;
  controller->KeyboardFocusLostEvent();
  DALI_TEST_EQUALS(impl.mEventData->mState, Text::EventData::INACTIVE, TEST_LOCATION);
  DALI_TEST_EQUALS(impl.mEventData->mLeftSelectionPosition, 3u, TEST_LOCATION);
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(220.0f, 100.0f));

  controller->SelectEvent(0.0f, 0.0f, Text::NONE);
  controller->Relayout(Size(220.0f, 100.0f));
  controller->SelectEvent(1u, 5u, Text::RANGE);
  controller->Relayout(Size(220.0f, 100.0f));

  Text::InputFilter filter;
  filter.SetAllowPattern("[0-9]");
  filter.SetDenyPattern("[7]");
  controller->SetInputFilter(filter);
  auto sendKey = [&](const char* keyName, int code, const char* keyString)
  {
    Dali::KeyEvent event = Dali::KeyEvent::New();
    event.SetKeyName(keyName);
    event.SetLogicalKey(keyName);
    event.SetKeyString(keyString);
    event.SetKeyCode(code);
    event.SetState(Dali::KeyEvent::DOWN);
    return controller->KeyEvent(event);
  };
  DALI_TEST_CHECK(sendKey("x", 120, "x"));
  DALI_TEST_CHECK(sendKey("7", 55, "7"));
  DALI_TEST_CHECK(sendKey("4", 52, "4"));
  controller->Relayout(Size(220.0f, 100.0f));
  controller->SetInputFilter(Text::InputFilter::None());

  namespace Im = Dali::Integration::InputMethodContext;
  auto getResult = controller->OnInputMethodContextEvent(
    inputMethodContext, Im::EventData(Im::GET_SURROUNDING, Dali::String(), 0, 0));
  DALI_TEST_CHECK(getResult.update);
  auto privateResult = controller->OnInputMethodContextEvent(
    inputMethodContext, Im::EventData(Im::PRIVATE_COMMAND, Dali::String(), 0, 0));
  DALI_TEST_CHECK(privateResult.update);
  controller->OnInputMethodContextEvent(inputMethodContext, Im::EventData(Im::SELECTION_SET, 2, 2));
  controller->OnInputMethodContextEvent(inputMethodContext, Im::EventData(Im::SELECTION_SET, 1, 4));
  controller->OnInputMethodContextEvent(
    inputMethodContext, Im::EventData(Im::COMMIT, Dali::String("Q"), 0, 0));
  controller->Relayout(Size(220.0f, 100.0f));
  controller->OnInputMethodContextEvent(
    inputMethodContext, Im::EventData(Im::DELETE_SURROUNDING, Dali::String(), -1, 1));
  controller->Relayout(Size(220.0f, 100.0f));
  controller->OnInputMethodContextEvent(
    inputMethodContext, Im::EventData(Im::VOID, Dali::String(), 0, 0));
  END_TEST;
}

int UtcDaliTextControllerAnchorClickAndHitTestP(void)
{
  struct AnchorObserver : Dali::Ui::Integration::Text::AnchorControlInterface
  {
    bool AnchorClicked(uint32_t, std::string&) override
    {
      return false;
    }

    void EmitAnchorClicked(const std::string& clickedHref) override
    {
      ++clickedCount;
      lastHref = clickedHref;
    }

    uint32_t clickedCount{0u};
    std::string lastHref;
  };

  UiTestApplication application;
  AnchorObserver observer;
  Text::ControllerPtr controller = Text::Controller::New();
  controller->SetAnchorControlInterface(&observer);
  controller->SetText("anchored text");
  controller->Relayout(Size(240.0f, 60.0f));

  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  auto& logicalModel = *impl.mModel->mLogicalModel;
  const Text::Length textLength = static_cast<Text::Length>(logicalModel.mText.Count());
  Text::ColorRun colorRun;
  colorRun.characterRun.characterIndex = 0u;
  colorRun.characterRun.numberOfCharacters = textLength;
  colorRun.color = Color::BLUE;
  const uint32_t colorRunIndex = static_cast<uint32_t>(logicalModel.mColorRuns.Count());
  logicalModel.mColorRuns.PushBack(colorRun);
  Text::UnderlinedCharacterRun underlineRun;
  underlineRun.characterRun.characterIndex = 0u;
  underlineRun.characterRun.numberOfCharacters = textLength;
  const uint32_t underlineRunIndex = static_cast<uint32_t>(logicalModel.mUnderlinedCharacterRuns.Count());
  logicalModel.mUnderlinedCharacterRuns.PushBack(underlineRun);

  Text::Anchor anchor{};
  anchor.startIndex = 0u;
  anchor.endIndex = textLength;
  anchor.href = new char[8]{'t', 'e', 's', 't', ':', '/', '/', '\0'};
  anchor.colorRunIndex = colorRunIndex;
  anchor.underlinedCharacterRunIndex = underlineRunIndex;
  anchor.isMarkupClickedColorSet = true;
  anchor.markupClickedColor = Color::RED;
  logicalModel.mAnchors.PushBack(anchor);

  std::string href;
  DALI_TEST_CHECK(!controller->AnchorClickEvent(textLength, href));
  DALI_TEST_CHECK(controller->AnchorClickEvent(1u, href));
  DALI_TEST_EQUALS(href, std::string("test://"), TEST_LOCATION);
  DALI_TEST_CHECK(logicalModel.mAnchors[0u].isClicked);
  DALI_TEST_EQUALS(logicalModel.mColorRuns[colorRunIndex].color, Color::RED, TEST_LOCATION);
  DALI_TEST_EQUALS(logicalModel.mUnderlinedCharacterRuns[underlineRunIndex].properties.color,
                   Color::RED, TEST_LOCATION);
  DALI_TEST_CHECK(controller->AnchorClickEvent(1u, href));
  controller->AnchorEvent(5.0f, 10.0f);
  DALI_TEST_CHECK(observer.clickedCount > 0u);
  DALI_TEST_EQUALS(observer.lastHref, std::string("test://"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSelectionWithoutGlyphGeometryP(void)
{
  UiTestApplication  application;
  auto               controller = Text::Controller::New();
  auto               decorator  = Text::Decorator::New(*controller, *controller);
  InputMethodContext context;
  controller->EnableTextInput(decorator, context);
  controller->SetSelectionEnabled(true);
  controller->SetText("ABCD");
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(240.0f, 60.0f));
  auto& impl           = Text::Controller::Impl::GetImplementation(*controller);
  auto  removeGeometry = [&]()
  {
    impl.mModel->mVisualModel->ClearGlyphData();
  };
  controller->SetGrabHandleEnabled(true);
  controller->SelectText(1u, 3u);
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_CHECK(decorator->IsHandleActive(Text::LEFT_SELECTION_HANDLE));
  removeGeometry();
  impl.RepositionSelectionHandles();
  DALI_TEST_CHECK(!decorator->IsHighlightActive());
  DALI_TEST_CHECK(!decorator->IsHandleActive(Text::LEFT_SELECTION_HANDLE));
  DALI_TEST_CHECK(!decorator->IsHandleActive(Text::RIGHT_SELECTION_HANDLE));
  DALI_TEST_CHECK(impl.mModel->mVisualModel->mCharactersToGlyph.Empty());
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("BC"), TEST_LOCATION);
  impl.ChangeState(Text::EventData::EDITING);
  impl.RepositionSelectionHandles(10.f, 10.f, Text::Controller::NoTextTap::HIGHLIGHT);
  DALI_TEST_EQUALS(impl.mEventData->mState, Text::EventData::EDITING, TEST_LOCATION);
  controller->SetPrimaryCursorPosition(2u, true);
  auto key = Dali::KeyEvent::New();
  key.SetState(Dali::KeyEvent::DOWN);
  key.SetKeyName("Left");
  key.SetKeyCode(Dali::DALI_KEY_CURSOR_LEFT);
  controller->KeyEvent(key);
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 1u, TEST_LOCATION);
  key.SetKeyName("Right");
  key.SetKeyCode(Dali::DALI_KEY_CURSOR_RIGHT);
  controller->KeyEvent(key);
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 2u, TEST_LOCATION);
  controller->SelectText(1u, 3u);
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("BC"), TEST_LOCATION);
  DALI_TEST_CHECK(controller->SetTextLanguage("ja-JP"));
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_CHECK(decorator->IsHighlightActive());
  DALI_TEST_CHECK(decorator->IsHandleActive(Text::LEFT_SELECTION_HANDLE));
  DALI_TEST_CHECK(decorator->IsHandleActive(Text::RIGHT_SELECTION_HANDLE));
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("BC"), TEST_LOCATION);
  namespace Im = Dali::Integration::InputMethodContext;
  controller->OnInputMethodContextEvent(context, Im::EventData(Im::COMMIT, Dali::String("X"), 0, 0));
  controller->Relayout(Size(240.0f, 60.0f));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("AXD"), TEST_LOCATION);
  removeGeometry();
  controller->SelectWholeText();
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("AXD"), TEST_LOCATION);
  key.SetKeyName("BackSpace");
  key.SetKeyCode(Dali::DALI_KEY_BACKSPACE);
  controller->KeyEvent(key);
  controller->Relayout(Size(240.0f, 60.0f));
  text.clear();
  controller->GetText(text);
  DALI_TEST_CHECK(text.empty());
  controller->SelectWholeText();
  controller->Relayout(Size(240.0f, 60.0f));
  DALI_TEST_EQUALS(impl.mEventData->mState, Text::EventData::EDITING, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextControllerTapAndPopupSelectionP(void)
{
  UiTestApplication application;
  Text::ControllerPtr controller = Text::Controller::New();
  Text::DecoratorPtr decorator = Text::Decorator::New(*controller, *controller);
  InputMethodContext inputMethodContext;
  controller->EnableTextInput(decorator, inputMethodContext);
  controller->SetSelectionEnabled(true);
  controller->SetText("tap popup selection");
  controller->Relayout(Size(240.0f, 60.0f));
  controller->KeyboardFocusGainEvent();
  controller->Relayout(Size(240.0f, 60.0f));

  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  auto& popupCallback = static_cast<TextSelectionPopupCallbackInterface&>(*controller);
  popupCallback.TextPopupButtonTouched(Text::InputCommandType::NONE);
  popupCallback.TextPopupButtonTouched(Text::InputCommandType::SELECT);
  controller->Relayout(Size(240.0f, 60.0f));
  controller->SetSelectionEnabled(false);
  popupCallback.TextPopupButtonTouched(Text::InputCommandType::SELECT);
  controller->SetSelectionEnabled(true);

  impl.mEventData->mState = Text::EventData::EDITING_WITH_POPUP;
  controller->TapEvent(1u, 10.0f, 10.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  impl.mEventData->mState = Text::EventData::EDITING_WITH_PASTE_POPUP;
  controller->TapEvent(1u, 20.0f, 10.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  controller->TapEvent(2u, 20.0f, 10.0f);
  controller->Relayout(Size(240.0f, 60.0f));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("tap popup selection"), TEST_LOCATION);
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(
    Text::LEFT_SELECTION_HANDLE_MARKER, Text::HANDLE_PRESSED, 10.0f, 10.0f);
  static_cast<Text::Decorator::ControllerInterface&>(*controller).DecorationEvent(
    Text::RIGHT_SELECTION_HANDLE_MARKER, Text::HANDLE_PRESSED, 10.0f, 10.0f);
  Text::ControllerPtr withoutInput = Text::Controller::New();
  static_cast<TextSelectionPopupCallbackInterface&>(*withoutInput).TextPopupButtonTouched(
    Text::InputCommandType::NONE);
  END_TEST;
}

int UtcDaliTextInputSingleLineInsertDeleteBeforeLayoutP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abcdef", size);
  controller->SetPrimaryCursorPosition(1u, true);

  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "x", 0, 1));
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -1, 1));
  controller->Relayout(size);

  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("abcdef"), TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 1u, TEST_LOCATION);
  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_EQUALS(impl.mModel->mVisualModel->mCharactersToGlyph.Count(), 6u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputEditsAcrossParagraphsBeforeLayoutP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 160.f);
  auto               controller = NewInputController(context, "ab\ncdef\ngh", size, true);

  controller->SetPrimaryCursorPosition(1u, true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "x", 0, 1));
  controller->SetPrimaryCursorPosition(10u, true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "y", 0, 1));
  controller->Relayout(size);

  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("axb\ncdef\ngyh"), TEST_LOCATION);
  auto&       impl       = Text::Controller::Impl::GetImplementation(*controller);
  const auto& paragraphs = impl.mModel->mLogicalModel->mParagraphInfo;
  DALI_TEST_EQUALS(paragraphs.Count(), 3u, TEST_LOCATION);
  DALI_TEST_EQUALS(paragraphs[1].characterRun.characterIndex, 4u, TEST_LOCATION);
  DALI_TEST_EQUALS(paragraphs[1].characterRun.numberOfCharacters, 5u, TEST_LOCATION);
  DALI_TEST_EQUALS(paragraphs[2].characterRun.characterIndex, 9u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputRejectInvalidDeleteRangeP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  const std::string  original   = "abe\u0301xyz";
  auto               controller = NewInputController(context, original, size);
  controller->SetPrimaryCursorPosition(2u, true);

  const auto checkRejected = [&](int offset, int count)
  {
    controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", offset, count));
    std::string text;
    controller->GetText(text);
    DALI_TEST_EQUALS(text, original, TEST_LOCATION);
    DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 2u, TEST_LOCATION);
    DALI_TEST_CHECK(Text::Controller::Impl::GetImplementation(*controller).mModifyEvents.Empty());
  };
  checkRejected(0, 0);
  checkRejected(0, -1);
  checkRejected(-3, 1);
  checkRejected(INT32_MAX, 1);

  // An excessive length alone is not a clear-all request.
  checkRejected(0, INT32_MAX);
  checkRejected(-3, 10);
  checkRejected(-2, 99);

  // A positive request must still be honored.
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -1, 1));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("ae\u0301xyz"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSurroundingClearAllP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "a\uAC00cd", size);
  auto&              impl       = Text::Controller::Impl::GetImplementation(*controller);
  controller->SetPrimaryCursorPosition(2u, true);

  // A full clear shows the placeholder. A subsequent delete must leave it alone.
  controller->SetPlaceholderText(Text::Controller::PLACEHOLDER_TYPE_ACTIVE, "hint");
  controller->SetPlaceholderText(Text::Controller::PLACEHOLDER_TYPE_INACTIVE, "hint");
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", INT32_MIN / 2, INT32_MAX));
  controller->Relayout(size);
  DALI_TEST_EQUALS(controller->GetNumberOfCharacters(), 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 0u, TEST_LOCATION);
  DALI_TEST_CHECK(impl.IsShowingPlaceholderText());
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
  DALI_TEST_CHECK(impl.IsShowingPlaceholderText());
  DALI_TEST_CHECK(impl.mModifyEvents.Empty());
  END_TEST;
}

int UtcDaliTextInputDeleteWholePreeditThenCommitP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abXYcd", size);
  controller->SetPrimaryCursorPosition(2u, true);

  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "x", 0, 1));
  controller->Relayout(size);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -1, 1));
  controller->Relayout(size);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "Z", 0, 1));

  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("abZXYcd"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputShortenedPreeditUnderlineP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "", size);
  auto               builder    = Text::StyledTextBuilder::New("abcd");
  DALI_TEST_CHECK(builder.SetSpan(Text::UnderlineSpan::New(Text::Underline()), 0u, 1u));
  controller->SetStyledText(builder.Build());
  controller->Relayout(size);
  controller->SetPrimaryCursorPosition(2u, true);
  ScopedPreeditStyles underline({TestIme::PreeditStyle::UNDERLINE}, 3u);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "xyz", 0, 3));
  controller->Relayout(size);
  const auto& runs = Text::Controller::Impl::GetImplementation(*controller).mModel->mVisualModel->mUnderlineRuns;
  DALI_TEST_EQUALS(runs.Count(), 2u, TEST_LOCATION);

  // The previous attribute would now underline the committed 'c'.
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -2, 1));
  controller->Relayout(size);
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("abxzcd"), TEST_LOCATION);
  // Only the original underline on 'a' should remain.
  DALI_TEST_EQUALS(runs.Count(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(runs[0u].glyphRun.glyphIndex, 0u, TEST_LOCATION);
  DALI_TEST_EQUALS(runs[0u].glyphRun.numberOfGlyphs, 1u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputDeletedPreeditAttributeP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abcd", size);
  controller->SetPrimaryCursorPosition(2u, true);
  ScopedPreeditStyles reverse({TestIme::PreeditStyle::REVERSE});
  const auto&         logical = *Text::Controller::Impl::GetImplementation(*controller).mModel->mLogicalModel;
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "xyz", 0, 3));
  controller->Relayout(size);
  DALI_TEST_EQUALS(logical.mBackgroundColorRuns.Count(), 1u, TEST_LOCATION);

  // Removing the highlighted 'x' must not transfer its attribute to 'y'.
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -3, 1));
  controller->Relayout(size);
  DALI_TEST_CHECK(logical.mBackgroundColorRuns.Empty());
  DALI_TEST_CHECK(logical.mColorRuns.Empty());

  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "tu", 0, 2));
  controller->Relayout(size);
  DALI_TEST_EQUALS(logical.mBackgroundColorRuns.Count(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(logical.mBackgroundColorRuns[0u].characterRun.characterIndex, 2u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputDeleteBeforePreeditOriginP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abcdWXYZ", size);
  controller->SetPrimaryCursorPosition(4u, true);

  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "123", 0, 3));
  controller->Relayout(size);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -6, 2));
  {
    ScopedPreeditStyles underline({TestIme::PreeditStyle::UNDERLINE});
    controller->Relayout(size);
  }

  auto&       impl  = Text::Controller::Impl::GetImplementation(*controller);
  const auto& lines = impl.mModel->mVisualModel->mUnderlineRuns;
  DALI_TEST_CHECK(lines.Count() >= 1u);
  DALI_TEST_EQUALS(lines[lines.Count() - 1u].glyphRun.glyphIndex, 2u, TEST_LOCATION);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "Z", 0, 1));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("adZWXYZ"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputPreeditInsideMappedPairP(void)
{
  UiTestApplication application;
  auto              shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 0x1F1F0u, 0x1F1F7u);
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  const std::string  original   = "ab\U0001F1F0\U0001F1F7cd";
  auto               controller = NewInputController(context, original, size);
  controller->SetPrimaryCursorPosition(2u, true);

  const auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_EQUALS(impl.mModel->mVisualModel->mGlyphs.Count(), 5u, TEST_LOCATION);

  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "x", 0, 1));
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "", 0, 0));

  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, original, TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 2u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputDoNotReuseEqualLengthMappingP(void)
{
  UiTestApplication application;
  auto              shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 0x1F1F0u, 0x1F1F7u);
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "ab\U0001F1F0\U0001F1F7cd", size);

  const auto& visual = *Text::Controller::Impl::GetImplementation(*controller).mModel->mVisualModel;
  DALI_TEST_EQUALS(visual.mGlyphs.Count(), 5u, TEST_LOCATION);

  unsigned int start = 2u;
  unsigned int end   = 4u;
  controller->SetTextSelectionRange(&start, &end);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "xy", 0, 0));
  controller->SetPrimaryCursorPosition(2u, true);
  auto key = KeyEvent::New();
  key.SetState(KeyEvent::DOWN);
  key.SetKeyName("Delete");
  key.SetKeyCode(Dali::DALI_KEY_DELETE);
  controller->KeyEvent(key);

  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("abycd"), TEST_LOCATION);
  controller->Relayout(size);
  DALI_TEST_EQUALS(visual.mCharactersToGlyph.Count(), 5u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputPendingAppendAcrossZeroSizeP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 120.f);
  auto               controller = NewInputController(context, "abc\n", size, true);
  controller->SetPrimaryCursorPosition(4u, true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "xy", 0, 0));
  controller->SetPrimaryCursorPosition(5u, true);
  controller->Relayout(Size(0.f, 0.f));
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
  auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_EQUALS(impl.mTextUpdateInfo.mNumberOfCharactersToAdd, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(impl.mTextUpdateInfo.mNumberOfCharactersToRemove, 0u, TEST_LOCATION);
  controller->Relayout(size);
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("abc\nx"), TEST_LOCATION);
  DALI_TEST_EQUALS(impl.mModel->mVisualModel->mCharactersToGlyph.Count(), 5u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSurroundingClusterAtCursorP(void)
{
  UiTestApplication application;
  auto              shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 0x1F1F0u, 0x1F1F7u);
  const Size size(240.f, 60.f);
  for(unsigned int caret : {1u, 2u, 3u, 4u})
  {
    InputMethodContext context;
    auto               controller = NewInputController(context, "a\U0001F1F0\U0001F1F7b", size);
    controller->SetPrimaryCursorPosition(caret, true);

    const auto& visual = *Text::Controller::Impl::GetImplementation(*controller).mModel->mVisualModel;
    DALI_TEST_EQUALS(visual.mGlyphs.Count(), 3u, TEST_LOCATION);

    const int offset = caret == 4u ? -3 : (caret == 1u ? 0 : -1);
    controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", offset, 1));
    std::string text;
    controller->GetText(text);
    const std::string expected = (caret == 1u || caret == 3u) ? "ab" : "a\U0001F1F7b";
    DALI_TEST_EQUALS(text, expected, TEST_LOCATION);
    DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 1u, TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliTextInputPreeditUnderlineInsideClusterP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 'f', 'i');
  auto controller = NewInputController(context, "fi", size);
  controller->SetPrimaryCursorPosition(2u, true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "fi", 0, 2));

  auto&       impl   = Text::Controller::Impl::GetImplementation(*controller);
  const auto& visual = *impl.mModel->mVisualModel;
  {
    // A style-only update must ignore the mapping from before composition.
    ScopedPreeditStyles valid({TestIme::PreeditStyle::UNDERLINE});
    impl.UpdateModel(Text::Controller::COLOR);
    DALI_TEST_CHECK(visual.mUnderlineRuns.Empty());
  }
  {
    ScopedPreeditStyles invalid({TestIme::PreeditStyle::UNDERLINE}, 3u);
    controller->Relayout(size);
    DALI_TEST_CHECK(visual.mUnderlineRuns.Empty());
  }
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::PRE_EDIT, "fi", 0, 2));
  // The one-character attribute ends inside the second ligature.
  ScopedPreeditStyles underline({TestIme::PreeditStyle::UNDERLINE});
  controller->Relayout(size);
  DALI_TEST_EQUALS(visual.mGlyphs.Count(), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(visual.mUnderlineRuns.Count(), 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(visual.mUnderlineRuns[0u].glyphRun.glyphIndex, 1u, TEST_LOCATION);
  DALI_TEST_EQUALS(visual.mUnderlineRuns[0u].glyphRun.numberOfGlyphs, 1u, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputImeSelectionBeforeLayoutP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abcd", size);
  controller->SetPrimaryCursorPosition(2u, true);

  // The next IME request is relative to the selection, even within a single frame.
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::SELECTION_SET, 1, 4));
  const auto reply = controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::GET_SURROUNDING, "", 0, 0));
  DALI_TEST_EQUALS(reply.cursorPosition, 1, TEST_LOCATION);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 3));
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "X", 0, 1));

  // Processing the pending edits must preserve a later selection.
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::SELECTION_SET, 0, 2));
  controller->Relayout(size);
  // A range clamped to an empty interval must leave the selection intact.
  controller->SelectText(2u, 3u);
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("aX"), TEST_LOCATION);

  // A new text source must discard the selection in the old source.
  controller->SetStyledText(Text::StyledTextBuilder::New("xy").Build());
  const auto range = controller->GetTextSelectionRange();
  DALI_TEST_EQUALS(range.first, range.second, TEST_LOCATION);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "Z", 0, 1));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("xyZ"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSelectionConsumedBeforeLayoutP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "abcdef", size);

  controller->SelectText(1u, 3u);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "", 0, 0));
  // A subsequent cut must not use the consumed selection before layout.
  std::string text;
  Text::Controller::Impl::GetImplementation(*controller).RetrieveSelection(text, true);
  DALI_TEST_CHECK(text.empty());

  // Disabling new selections must not prevent an edit from clearing the old one.
  controller->SelectText(1u, 3u);
  controller->SetSelectionEnabled(false);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
  controller->Relayout(size);
  controller->SetSelectionEnabled(true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "X", 0, 1));
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("aXef"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputScrollToLogicalSelectionP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(80.f, 60.f);
  auto               controller = NewInputController(context, std::string(120u, 'x'), size);
  controller->SetPrimaryCursorPosition(0u, true);
  controller->Relayout(size);
  controller->SetPrimaryCursorPosition(120u, true);
  controller->Relayout(size);
  const auto& impl = Text::Controller::Impl::GetImplementation(*controller);
  DALI_TEST_CHECK(impl.mModel->mScrollPosition.x < 0.f);

  controller->SelectText(2u, 0u);
  controller->Relayout(size);
  DALI_TEST_EQUALS(impl.mModel->mScrollPosition.x, 0.f, 0.01f, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSurroundingDuringSelectionP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  auto               controller = NewInputController(context, "abcd", Size(240.f, 60.f));
  uint32_t           start      = 1u;
  uint32_t           end        = 3u;
  controller->SetTextSelectionRange(&start, &end);
  DALI_TEST_EQUALS(controller->GetSelectedText(), std::string("bc"), TEST_LOCATION);

  // The IME receives the smaller selection endpoint even after reading the selection.
  const auto reply = controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::GET_SURROUNDING, "", 0, 0));
  DALI_TEST_EQUALS(reply.cursorPosition, 1, TEST_LOCATION);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", -1, 1));
  DALI_TEST_CHECK(controller->GetSelectedText().empty());
  DALI_TEST_EQUALS(controller->GetPrimaryCursorPosition(), 0u, TEST_LOCATION);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "X", 0, 1));
  controller->Relayout(Size(240.f, 60.f));
  std::string text;
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("Xbcd"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputPasswordRefreshesScriptsP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               controller = NewInputController(context, "ab", size);
  auto&              logical    = *Text::Controller::Impl::GetImplementation(*controller).mModel->mLogicalModel;
  const auto         original   = logical.GetScript(0u);

  controller->SetPasswordMaskCharacter(0x1F1F0u);
  controller->SetPasswordMode(Text::PasswordMode::HIDE_ALL);
  controller->Relayout(size);
  const auto mask = logical.GetScript(0u);
  DALI_TEST_CHECK(mask != original);

  controller->SetPasswordMaskCharacter('*');
  controller->Relayout(size);
  DALI_TEST_CHECK(logical.GetScript(0u) != mask);

  controller->SetPasswordMode(Text::PasswordMode::NONE);
  controller->Relayout(size);
  DALI_TEST_EQUALS(logical.GetScript(0u), original, TEST_LOCATION);

  // The same flag glyph may represent a visible flag or a letter hidden by a mask.
  auto shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 0x1F1F0u, 0x1F1F7u);
  controller->SetPasswordMaskCharacter(0x1F1F7u);
  for(unsigned int visible : {1u, 2u})
  {
    controller->ShowFirstCharacters(visible);
    controller->SetText(visible == 1u ? "\U0001F1F0b" : "\U0001F1F0\U0001F1F7");
    controller->Relayout(size);
    const auto& visual = *Text::Controller::Impl::GetImplementation(*controller).mModel->mVisualModel;
    DALI_TEST_EQUALS(visual.mGlyphs.Count(), 1u, TEST_LOCATION);
    controller->SetPrimaryCursorPosition(0u, true);
    controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
    std::string text;
    controller->GetText(text);
    DALI_TEST_EQUALS(text, std::string(visible == 1u ? "b" : ""), TEST_LOCATION);
  }
  END_TEST;
}

int UtcDaliTextInputCursorScrollAfterColorChangeP(void)
{
  UiTestApplication application;
  const Size        size(100.f, 60.f);
  struct TapResult
  {
    float        scroll;
    unsigned int cursor;
  };
  const auto moveAndTap = [&size](bool changeColor)
  {
    InputMethodContext context;
    auto               controller = NewInputController(context, std::string(120u, 'x'), size);
    controller->SetPrimaryCursorPosition(0u, true);
    controller->Relayout(size);
    if(changeColor)
    {
      controller->SetInputColor(Color::RED);
    }
    controller->SetPrimaryCursorPosition(120u, true);
    const float scroll = Text::Controller::Impl::GetImplementation(*controller).mModel->mScrollPosition.x;
    controller->TapEvent(1u, 15.f, 5.f);
    controller->Relayout(size);
    return TapResult{scroll, controller->GetPrimaryCursorPosition()};
  };

  const auto expected = moveAndTap(false);
  const auto actual   = moveAndTap(true);
  DALI_TEST_CHECK(expected.scroll < 0.f);
  DALI_TEST_CHECK(expected.cursor < 120u);
  DALI_TEST_EQUALS(actual.scroll, expected.scroll, 0.01f, TEST_LOCATION);
  DALI_TEST_EQUALS(actual.cursor, expected.cursor, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputCursorAnchorAfterMeasurementP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(100.f, 60.f);
  const std::string  text(120u, 'x');
  auto               controller = NewInputController(context, text, size);
  auto&              impl       = Text::Controller::Impl::GetImplementation(*controller);

  // Requesting the natural size between two cursor moves should preserve
  // the same horizontal scroll position after the next layout.
  const auto moveCursor = [&controller, &size, &impl](bool measure)
  {
    controller->SetPrimaryCursorPosition(110u, true);
    controller->Relayout(size);
    if(measure)
    {
      controller->GetNaturalSize(false);
    }
    controller->SetPrimaryCursorPosition(40u, true);
    controller->Relayout(size);
    return impl.mModel->mScrollPosition.x;
  };

  const float expected = moveCursor(false);
  DALI_TEST_CHECK(expected < 0.f);
  DALI_TEST_EQUALS(moveCursor(true), expected, 0.01f, TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputSelectionStyleAfterInsertP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 120.f);
  auto               controller = NewInputController(context, "ab\ncd", size, true);
  controller->SetPrimaryCursorPosition(1u, true);
  controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::COMMIT, "X", 0, 1));
  unsigned int start = 4u;
  unsigned int end   = 6u;
  controller->SetTextSelectionRange(&start, &end);
  controller->SetInputFontFamily("Mock");
  controller->SetInputFontWeight(TextAbstraction::FontWeight::BOLD);
  controller->SetInputFontWidth(TextAbstraction::FontWidth::CONDENSED);
  controller->SetInputFontSlant(TextAbstraction::FontSlant::ITALIC);
  controller->Relayout(size);

  auto&                             impl = Text::Controller::Impl::GetImplementation(*controller);
  Ui::Integration::Text::InputStyle style;
  const auto&                       paragraphs = impl.mModel->mLogicalModel->mParagraphInfo;
  DALI_TEST_EQUALS(paragraphs.Count(), 2u, TEST_LOCATION);
  DALI_TEST_EQUALS(paragraphs[1u].characterRun.characterIndex, 4u, TEST_LOCATION);
  impl.mModel->mLogicalModel->RetrieveStyle(start, style);
  DALI_TEST_EQUALS(style.familyName, std::string("Mock"), TEST_LOCATION);
  DALI_TEST_EQUALS(style.weight, TextAbstraction::FontWeight::BOLD, TEST_LOCATION);
  DALI_TEST_EQUALS(style.width, TextAbstraction::FontWidth::CONDENSED, TEST_LOCATION);
  DALI_TEST_EQUALS(style.slant, TextAbstraction::FontSlant::ITALIC, TEST_LOCATION);

  controller->SetTextSelectionRange(&start, &end);
  std::string text;
  impl.RetrieveSelection(text, true);
  DALI_TEST_EQUALS(text, std::string("cd"), TEST_LOCATION);
  controller->GetText(text);
  DALI_TEST_EQUALS(text, std::string("aXb\n"), TEST_LOCATION);
  END_TEST;
}

int UtcDaliTextInputDeleteCombiningMarkAndReplacementP(void)
{
  UiTestApplication  application;
  InputMethodContext context;
  const Size         size(240.f, 60.f);
  auto               shaping = TextAbstraction::Shaping::Get();
  TextAbstraction::SetTestLigature(shaping, 'e', 0x0301u);
  auto controller = NewInputController(context, "", size);
  for(unsigned int imageStart : {1u, 2u})
  {
    auto builder = Text::StyledTextBuilder::New("e\u0301XYZb");
    DALI_TEST_CHECK(builder.SetSpan(Text::ImageSpan::New(Text::ImageAttributes("mock.png", Vector2(12.f, 12.f))), imageStart, 5u));
    controller->SetStyledText(builder.Build());
    controller->Relayout(size);

    controller->SetPrimaryCursorPosition(0u, true);
    controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
    std::string text;
    controller->GetText(text);
    // A replacement starting at the combining mark must survive the first delete.
    DALI_TEST_EQUALS(text, std::string(imageStart == 1u ? "\u0301XYZb" : "XYZb"), TEST_LOCATION);
    controller->Relayout(size);
    controller->OnInputMethodContextEvent(context, TestIme::EventData(TestIme::DELETE_SURROUNDING, "", 0, 1));
    controller->GetText(text);
    DALI_TEST_EQUALS(text, std::string("b"), TEST_LOCATION);
  }
  END_TEST;
}
