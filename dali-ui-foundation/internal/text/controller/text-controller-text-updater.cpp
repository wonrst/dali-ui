/*
 * Copyright (c) 2025 Samsung Electronics Co., Ltd.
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
 *
 */

// EXTERNAL INCLUDES
#include <dali/integration-api/debug.h>
#include <dali/public-api/math/math-utils.h>
#include <memory.h>
#include <atomic>
#include <climits>
#include <cstdint>

// INTERNAL INCLUDES
#include <dali-ui-foundation/integration-api/text/text-editable-control-interface.h>
#include <dali-ui-foundation/internal/text/character-set-conversion.h>
#include <dali-ui-foundation/internal/text/characters-helper-functions.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-impl.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-placeholder-handler.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-text-updater.h>
#include <dali-ui-foundation/internal/text/emoji-helper.h>
#include <dali-ui-foundation/internal/text/styled-text/styled-text-applier.h>

namespace
{
#if defined(DEBUG_ENABLED)
Debug::Filter* gLogFilter = Debug::Filter::New(Debug::NoLogging, true, "LOG_TEXT_CONTROLS");
#endif

float GetDpi()
{
  static uint32_t horizontalDpi = 0u;
  static uint32_t verticalDpi   = 0u;

  if(DALI_UNLIKELY(horizontalDpi == 0u))
  {
    Dali::TextAbstraction::FontClient fontClient = Dali::TextAbstraction::FontClient::Get();
    fontClient.GetDpi(horizontalDpi, verticalDpi);
  }
  return static_cast<float>(horizontalDpi);
}

uint64_t NextReplacementSourceRevision()
{
  static std::atomic<uint64_t> revision{0u};
  return revision.fetch_add(1u, std::memory_order_relaxed) + 1u;
}

} // namespace

namespace DALI_NAMESPACE
{
namespace Ui
{
namespace Text
{
void Controller::TextUpdater::SetText(Controller& controller, const std::string& text)
{
  DALI_LOG_INFO(gLogFilter, Debug::Verbose, "Controller::SetText\n");

  Controller::Impl& impl = *controller.mImpl;

  if(impl.mEventData)
  {
    impl.mEventData->mEditableStyledText.reset();
  }

  // Reset keyboard as text changed
  impl.ResetInputMethodContext();

  // Remove the previously set text and style.
  ResetText(controller);

  // Remove the style.
  impl.ClearStyleData();

  CharacterIndex lastCursorIndex = 0u;

  EventData*& eventData = impl.mEventData;

  if(!text.empty())
  {
    ModelPtr&        model        = impl.mModel;
    LogicalModelPtr& logicalModel = model->mLogicalModel;
    model->mVisualModel->SetTextColor(impl.mTextColor);

    const Length   textSize = static_cast<Dali::Ui::Text::Length>(text.size());
    const uint8_t* utf8     = reinterpret_cast<const uint8_t*>(text.c_str());

    //  Convert text into UTF-32
    Vector<Character>& utf32Characters = logicalModel->mText;
    utf32Characters.Resize(textSize);

    // Transform a text array encoded in utf8 into an array encoded in utf32.
    // It returns the actual number of characters.
    Length characterCount = Utf8ToUtf32(utf8, textSize, utf32Characters.Begin());
    utf32Characters.Resize(characterCount);

    DALI_ASSERT_DEBUG(textSize >= characterCount && "Invalid UTF32 conversion length");
    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "Controller::SetText %p UTF8 size %d, UTF32 size %d\n", &controller,
                  textSize, logicalModel->mText.Count());

    // The characters to be added.
    impl.mTextUpdateInfo.mNumberOfCharactersToAdd = static_cast<Dali::Ui::Text::Length>(logicalModel->mText.Count());

    // To reset the cursor position
    lastCursorIndex = characterCount;

    // Update the rest of the model during size negotiation
    impl.QueueModifyEvent(ModifyEvent::TEXT_REPLACED);

    // The natural size needs to be re-calculated.
    impl.mRecalculateNaturalSize    = true;
    impl.mRecalculateLayoutSize     = true;
    impl.mRecalculateHeightForWidth = true;
    impl.mModel->mVisualModel->SetHeightForWidth(Size::ZERO);

    // The text direction needs to be updated.
    impl.mUpdateTextDirection = true;

    // Apply modifications to the model
    impl.mOperationsPending = ALL_OPERATIONS;
  }
  else
  {
    if(nullptr != eventData)
    {
      PlaceholderHandler::ShowPlaceholderText(impl);
      if(!impl.IsShowingPlaceholderText())
      {
        impl.mModel->mVisualModel->SetLayoutSize(Size::ZERO);
      }
    }
    else
    {
      // Clear the layout size cache when the label's text is set to empty.
      impl.mModel->mVisualModel->SetLayoutSize(Size::ZERO);
    }
  }

  unsigned int oldCursorPos = (nullptr != eventData ? eventData->mPrimaryCursorPosition : 0);

  // Resets the cursor position.
  controller.ResetCursorPosition(lastCursorIndex);

  // Scrolls the text to make the cursor visible.
  impl.ResetScrollPosition();

  impl.RequestRelayout();
  impl.RequestAsyncRender();

  if(nullptr != eventData)
  {
    // Discard the old range before TextChanged can trigger a clipboard request.
    eventData->CollapseSelection();
    eventData->mEventQueue.clear();
  }

  // Do this last since it provides callbacks into application code.
  if(NULL != impl.mEditableControlInterface)
  {
    impl.mEditableControlInterface->CursorPositionChanged(oldCursorPos, lastCursorIndex);
    impl.mEditableControlInterface->TextChanged(true);
  }
}

void Controller::TextUpdater::SetStyledText(Controller& controller, const StyledText& styledText)
{
  DALI_LOG_INFO(gLogFilter, Debug::Verbose, "Controller::SetStyledText\n");

  Controller::Impl& impl = *controller.mImpl;

  // Reset keyboard as text changed
  impl.ResetInputMethodContext();

  // StyledText is a new content source, so clear previous text/style state first.
  ResetText(controller);
  impl.ClearStyleData();

  if(impl.mEventData)
  {
    if(styledText)
    {
      impl.mEventData->mEditableStyledText = std::make_unique<EditableStyledTextData>();
      impl.mEventData->mEditableStyledText->Set(styledText);
    }
    else
    {
      impl.mEventData->mEditableStyledText.reset();
    }
  }

  CharacterIndex lastCursorIndex = 0u;

  EventData*& eventData = impl.mEventData;

  ModelPtr&        model        = impl.mModel;
  LogicalModelPtr& logicalModel = model->mLogicalModel;

  const std::string styledPlainText = styledText ? std::string(styledText.GetText().CStr()) : std::string();

  ReplacementSourceSnapshot replacementSource =
    Dali::Ui::Internal::Text::StyledTextApplier::BuildReplacementSourceSnapshot(styledText,
                                                                                0u);
  if(replacementSource.hasValidReplacementSource)
  {
    replacementSource.sourceRevision            = NextReplacementSourceRevision();
    impl.GetOrCreateReplacementSourceSnapshot() = std::move(replacementSource);
  }

  if(styledText && !styledPlainText.empty())
  {
    model->mVisualModel->SetTextColor(impl.mTextColor);

    Dali::Ui::Internal::Text::StyledTextApplier::ApplyTextAndStyleRunsToLogicalModel(styledText,
                                                                                     *logicalModel,
                                                                                     GetDpi(),
                                                                                     impl.GetAnchorColor(),
                                                                                     impl.GetAnchorClickedColor());

    const Length characterCount = static_cast<Dali::Ui::Text::Length>(logicalModel->mText.Count());

    // The characters to be added.
    impl.mTextUpdateInfo.mNumberOfCharactersToAdd = characterCount;

    // To reset the cursor position
    lastCursorIndex = characterCount;

    // Update the rest of the model during size negotiation
    impl.QueueModifyEvent(ModifyEvent::TEXT_REPLACED);

    // The natural size needs to be re-calculated.
    impl.mRecalculateNaturalSize    = true;
    impl.mRecalculateLayoutSize     = true;
    impl.mRecalculateHeightForWidth = true;
    impl.mModel->mVisualModel->SetHeightForWidth(Size::ZERO);

    // The text direction needs to be updated.
    impl.mUpdateTextDirection = true;

    // Apply modifications to the model
    impl.mOperationsPending = ALL_OPERATIONS;
  }
  else
  {
    if(nullptr != eventData)
    {
      PlaceholderHandler::ShowPlaceholderText(impl);
      if(!impl.IsShowingPlaceholderText())
      {
        impl.mModel->mVisualModel->SetLayoutSize(Size::ZERO);
      }
    }
    else
    {
      // Clear the layout size cache when the label's text is set to empty.
      impl.mModel->mVisualModel->SetLayoutSize(Size::ZERO);
    }
  }

  unsigned int oldCursorPos = (nullptr != eventData ? eventData->mPrimaryCursorPosition : 0);

  // Resets the cursor position.
  controller.ResetCursorPosition(lastCursorIndex);

  // Scrolls the text to make the cursor visible.
  impl.ResetScrollPosition();

  impl.RequestRelayout();
  impl.RequestAsyncRender();

  if(nullptr != eventData)
  {
    // Discard the old range before TextChanged can trigger a clipboard request.
    eventData->CollapseSelection();
    eventData->mEventQueue.clear();
  }

  // Do this last since it provides callbacks into application code.
  if(NULL != impl.mEditableControlInterface)
  {
    impl.mEditableControlInterface->CursorPositionChanged(oldCursorPos, lastCursorIndex);
    impl.mEditableControlInterface->TextChanged(true);
  }
}

void Controller::TextUpdater::InsertText(Controller& controller, const std::string& text, Controller::InsertType type)
{
  Controller::Impl& impl      = *controller.mImpl;
  EventData*&       eventData = impl.mEventData;

  DALI_ASSERT_DEBUG(nullptr != eventData && "Unexpected InsertText")

  if(NULL == eventData)
  {
    return;
  }

  bool         removedPrevious  = false;
  bool         removedSelected  = false;
  bool         maxLengthReached = false;
  unsigned int oldCursorPos     = eventData->mPrimaryCursorPosition;

  DALI_LOG_INFO(gLogFilter, Debug::Verbose,
                "Controller::InsertText %p %s (%s) mPrimaryCursorPosition %d mPreEditFlag %d mPreEditStartPosition %d "
                "mPreEditLength %d\n",
                &controller, text.c_str(), (COMMIT == type ? "COMMIT" : "PRE_EDIT"), eventData->mPrimaryCursorPosition,
                eventData->mPreEditFlag, eventData->mPreEditStartPosition, eventData->mPreEditLength);

  ModelPtr&        model        = impl.mModel;
  LogicalModelPtr& logicalModel = model->mLogicalModel;

  // TODO: At the moment the underline runs are only for pre-edit.
  model->mVisualModel->mUnderlineRuns.Clear();

  // Remove the previous InputMethodContext pre-edit.
  if(eventData->mPreEditFlag && (0u != eventData->mPreEditLength))
  {
    if(eventData->mPreEditLength <= INT_MAX)
    {
      removedPrevious = RemoveText(controller, 0, static_cast<int>(eventData->mPreEditLength), DONT_UPDATE_INPUT_STYLE, true);
    }
    impl.ClearPreEditFlag();
  }
  else
  {
    // Remove the previous Selection.
    removedSelected = RemoveSelectedText(controller);
  }

  Vector<Character> utf32Characters;
  Length            characterCount = 0u;

  std::string redefinedText = text;
  if(!redefinedText.empty())
  {
    if(impl.mInputFilterProcessor != nullptr)
    {
      const bool filteredByAllow = impl.mInputFilterProcessor->ApplyAllowPattern(redefinedText);
      if(filteredByAllow && impl.mEditableControlInterface != nullptr)
      {
        // Signal emits when the string to be inserted is filtered by the allow pattern.
        impl.mEditableControlInterface->InputRejected(Text::InputFilter::RejectReason::NOT_ALLOWED);
      }

      const bool filteredByDeny = impl.mInputFilterProcessor->ApplyDenyPattern(redefinedText);

      if(filteredByDeny && impl.mEditableControlInterface != nullptr)
      {
        // Signal emits when the string to be inserted is filtered by the deny pattern.
        impl.mEditableControlInterface->InputRejected(Text::InputFilter::RejectReason::DENIED);
      }
    }

    //  Convert text into UTF-32
    utf32Characters.Resize(redefinedText.size());

    // This is a bit horrible but std::string returns a (signed) char*
    const uint8_t* utf8 = reinterpret_cast<const uint8_t*>(redefinedText.c_str());

    // Transform a text array encoded in utf8 into an array encoded in utf32.
    // It returns the actual number of characters.
    characterCount = Utf8ToUtf32(utf8, static_cast<uint32_t>(redefinedText.size()), utf32Characters.Begin());
    utf32Characters.Resize(characterCount);

    DALI_ASSERT_DEBUG(redefinedText.size() >= utf32Characters.Count() && "Invalid UTF32 conversion length");
    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "UTF8 size %d, UTF32 size %d\n", redefinedText.size(),
                  utf32Characters.Count());
  }

  if(0u != utf32Characters.Count()) // Check if Utf8ToUtf32 conversion succeeded
  {
    const bool wasShowingPlaceholder = impl.IsShowingPlaceholderText();
    if(wasShowingPlaceholder)
    {
      ResetText(controller);
    }

    impl.ChangeState(EventData::EDITING);

    // Handle the InputMethodContext (predicitive text) state changes
    if(COMMIT == type)
    {
      impl.ClearPreEditFlag();
    }

    const Length numberOfCharactersInModel = static_cast<Dali::Ui::Text::Length>(logicalModel->mText.Count());

    // Restrict new text to fit within Maximum characters setting.
    Length temp_length      = (impl.mMaximumNumberOfCharacters > numberOfCharactersInModel
                                 ? impl.mMaximumNumberOfCharacters - numberOfCharactersInModel
                                 : 0);
    Length maxSizeOfNewText = std::min(temp_length, characterCount);
    maxLengthReached        = (characterCount > maxSizeOfNewText);

    if(wasShowingPlaceholder && maxSizeOfNewText > 0u)
    {
      // Let the new layout and cursor determine scrolling without the placeholder's pan offset.
      impl.ResetScrollPosition();
    }

    // The cursor position.
    CharacterIndex& cursorIndex = eventData->mPrimaryCursorPosition;
    cursorIndex                 = impl.NormalizeReplacementBoundary(cursorIndex,
                                                                    ReplacementEditNormalizer::BoundaryAffinity::TRAILING);

    if(PRE_EDIT == type)
    {
      // Use the normalized insertion point and the accepted length.
      eventData->mPreEditStartPosition = cursorIndex;
      eventData->mPreEditLength        = maxSizeOfNewText;
      eventData->mPreEditStyleLength   = maxSizeOfNewText;
      eventData->mPreEditFlag          = maxSizeOfNewText != 0u;
    }

    impl.PrepareEditableTextEdit(cursorIndex, 0u, maxSizeOfNewText);

    // Update the text's style.

    // Updates the text style runs by adding characters.
    logicalModel->UpdateTextStyleRuns(cursorIndex, maxSizeOfNewText);

    // Get the character index from the cursor index.
    const CharacterIndex styleIndex = (cursorIndex > 0u) ? cursorIndex - 1u : 0u;

    // Retrieve the text's style for the given index.
    Ui::Integration::Text::InputStyle style;
    impl.RetrieveDefaultInputStyle(style);
    logicalModel->RetrieveStyle(styleIndex, style);

    Ui::Integration::Text::InputStyle& inputStyle = eventData->mInputStyle;

    // Whether to add a new text color run.
    const bool addColorRun = (style.textColor != inputStyle.textColor) && !inputStyle.isDefaultColor;

    // Whether to add a new font run.
    const bool addFontNameRun   = (style.familyName != inputStyle.familyName) && inputStyle.isFamilyDefined;
    const bool addFontWeightRun = (style.weight != inputStyle.weight) && inputStyle.isWeightDefined;
    const bool addFontWidthRun  = (style.width != inputStyle.width) && inputStyle.isWidthDefined;
    const bool addFontSlantRun  = (style.slant != inputStyle.slant) && inputStyle.isSlantDefined;
    const bool addFontSizeRun   = (!Dali::Equals(style.size, inputStyle.size)) && inputStyle.isSizeDefined;

    // Add style runs.
    if(addColorRun)
    {
      const VectorBase::SizeType numberOfRuns = logicalModel->mColorRuns.Count();
      logicalModel->mColorRuns.Resize(numberOfRuns + 1u);

      ColorRun& colorRun                       = *(logicalModel->mColorRuns.Begin() + numberOfRuns);
      colorRun.color                           = inputStyle.textColor;
      colorRun.characterRun.characterIndex     = cursorIndex;
      colorRun.characterRun.numberOfCharacters = maxSizeOfNewText;
    }

    if(addFontNameRun || addFontWeightRun || addFontWidthRun || addFontSlantRun || addFontSizeRun)
    {
      const VectorBase::SizeType numberOfRuns = logicalModel->mFontDescriptionRuns.Count();
      logicalModel->mFontDescriptionRuns.Resize(numberOfRuns + 1u);

      FontDescriptionRun& fontDescriptionRun = *(logicalModel->mFontDescriptionRuns.Begin() + numberOfRuns);

      if(addFontNameRun)
      {
        fontDescriptionRun.familyLength = static_cast<Dali::Ui::Text::Length>(inputStyle.familyName.size());
        fontDescriptionRun.familyName   = new char[fontDescriptionRun.familyLength];
        memcpy(fontDescriptionRun.familyName, inputStyle.familyName.c_str(), fontDescriptionRun.familyLength);
        fontDescriptionRun.familyDefined = true;

        // The memory allocated for the font family name is freed when the font description is removed from the logical
        // model.
      }

      if(addFontWeightRun)
      {
        fontDescriptionRun.weight        = inputStyle.weight;
        fontDescriptionRun.weightDefined = true;
      }

      if(addFontWidthRun)
      {
        fontDescriptionRun.width        = inputStyle.width;
        fontDescriptionRun.widthDefined = true;
      }

      if(addFontSlantRun)
      {
        fontDescriptionRun.slant        = inputStyle.slant;
        fontDescriptionRun.slantDefined = true;
      }

      if(addFontSizeRun)
      {
        // Stored unscaled like FontSpan runs; font validation applies the effective text scale once.
        fontDescriptionRun.size        = static_cast<PointSize26Dot6>(inputStyle.size * 64.f);
        fontDescriptionRun.sizeDefined = true;
      }

      fontDescriptionRun.characterRun.characterIndex     = cursorIndex;
      fontDescriptionRun.characterRun.numberOfCharacters = maxSizeOfNewText;
    }

    // Insert at current cursor position.
    Vector<Character>& modifyText = logicalModel->mText;

    auto pos = modifyText.End();
    if(cursorIndex < numberOfCharactersInModel)
    {
      pos = modifyText.Begin() + cursorIndex;
    }
    unsigned int realPos = static_cast<unsigned int>(pos - modifyText.Begin());
    modifyText.Insert(pos, utf32Characters.Begin(), utf32Characters.Begin() + maxSizeOfNewText);

    if(NULL != impl.mEditableControlInterface)
    {
      std::string insertedText;
      Utf32ToUtf8(utf32Characters.Begin(), maxSizeOfNewText, insertedText);
      impl.mEditableControlInterface->TextInserted(realPos, maxSizeOfNewText, insertedText);
    }

    TextUpdateInfo& textUpdateInfo = impl.mTextUpdateInfo;

    // Mark the first paragraph to be updated.
    if(Layout::Engine::SINGLE_LINE_BOX == impl.mLayoutEngine.GetLayout())
    {
      textUpdateInfo.SetFullUpdate(static_cast<Length>(modifyText.Count()));
    }
    else
    {
      textUpdateInfo.AccumulateEdit(cursorIndex, 0u, maxSizeOfNewText);
    }

    // Update the cursor index.
    cursorIndex += maxSizeOfNewText;
    eventData->CollapseSelection();

    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "Inserted %d characters, new size %d new cursor %d\n", maxSizeOfNewText,
                  logicalModel->mText.Count(), eventData->mPrimaryCursorPosition);
  }
  else
  {
    // Empty or fully filtered updates end composition. The previous
    // preedit must be removed before its origin and length are cleared.
    impl.ClearPreEditFlag();
  }

  if((0u == logicalModel->mText.Count()) && impl.IsPlaceholderAvailable())
  {
    // Show place-holder if empty after removing the pre-edit text
    PlaceholderHandler::ShowPlaceholderText(impl);
    eventData->mUpdateCursorPosition = true;
    impl.ClearPreEditFlag();
  }
  else if(removedPrevious || removedSelected || (0 != utf32Characters.Count()))
  {
    // Queue an inserted event
    impl.QueueModifyEvent(ModifyEvent::TEXT_INSERTED);

    eventData->mUpdateCursorPosition = true;
    if(removedSelected)
    {
      eventData->mScrollAfterDelete = true;
    }
    else
    {
      eventData->mScrollAfterUpdatePosition = true;
    }
  }

  if(nullptr != impl.mEditableControlInterface)
  {
    impl.mEditableControlInterface->CursorPositionChanged(oldCursorPos, eventData->mPrimaryCursorPosition);
  }

  if(maxLengthReached)
  {
    DALI_LOG_INFO(gLogFilter, Debug::Verbose, "MaxLengthReached (%d)\n", logicalModel->mText.Count());

    impl.ResetInputMethodContext();

    if(NULL != impl.mEditableControlInterface)
    {
      // Do this last since it provides callbacks into application code
      impl.mEditableControlInterface->MaximumLengthReached();
    }
  }
}

void Controller::TextUpdater::PasteText(Controller& controller, const std::string& stringToPaste)
{
  InsertText(controller, stringToPaste, Text::Controller::COMMIT);
  Controller::Impl& impl = *controller.mImpl;
  impl.ChangeState(EventData::EDITING);
  impl.RequestRelayout();

  if(NULL != impl.mEditableControlInterface)
  {
    // Do this last since it provides callbacks into application code
    impl.mEditableControlInterface->TextChanged(true);
  }
}

namespace
{
/**
 * @brief Checks whether a cluster can be deleted as source text.
 * @param[in] impl The controller that owns the hidden input and replacement data.
 * @param[in] cluster A non-empty cluster within the current text.
 * @return False if any part of the cluster is masked or replaced for display.
 */
bool CanExpandDeletion(const Controller::Impl& impl, const CharacterRun& cluster)
{
  const CharacterIndex start = cluster.characterIndex;
  const CharacterIndex end   = start + cluster.numberOfCharacters;
  if(impl.mHiddenInput)
  {
    const auto mode  = impl.mHiddenInput->GetMode();
    const auto count = impl.mHiddenInput->GetSubstituteCount();
    if(mode != HiddenText::Mode::NONE && !(mode == HiddenText::Mode::HIDE_COUNT && start >= count) &&
       !(mode == HiddenText::Mode::SHOW_COUNT && end <= count))
    {
      return false;
    }
  }
  if(impl.HasValidReplacementSource())
  {
    for(const auto& run : impl.GetReplacementSourceSnapshot().runs)
    {
      const auto&    range    = run.logicalCharacterRange;
      const uint64_t rangeEnd = static_cast<uint64_t>(range.characterIndex) + range.numberOfCharacters;
      if(range.characterIndex < end && start < rangeEnd)
      {
        return false;
      }
    }
  }
  return true;
}
} // namespace

bool Controller::TextUpdater::RemoveText(Controller& controller, int cursorOffset, int numberOfCharacters,
                                         UpdateInputStyleType type, bool isDeletingPreEdit)
{
  Controller::Impl& impl      = *controller.mImpl;
  EventData*&       eventData = impl.mEventData;

  if(nullptr == eventData || numberOfCharacters <= 0)
  {
    return false;
  }

  ModelPtr&        model        = impl.mModel;
  LogicalModelPtr& logicalModel = model->mLogicalModel;
  VisualModelPtr&  visualModel  = model->mVisualModel;

  DALI_LOG_INFO(gLogFilter, Debug::General,
                "Controller::RemoveText %p mText.Count() %d cursor %d cursorOffset %d numberOfCharacters %d\n",
                &controller, logicalModel->mText.Count(), eventData->mPrimaryCursorPosition, cursorOffset,
                numberOfCharacters);

  if(!impl.IsShowingPlaceholderText())
  {
    // Delete at current cursor position
    Vector<Character>& currentText         = logicalModel->mText;
    CharacterIndex&    previousCursorIndex = eventData->mPrimaryCursorPosition;

    const Length count = static_cast<Length>(currentText.Count());

    const bool selecting = (eventData->mState == EventData::SELECTING) || (eventData->mState == EventData::SELECTION_HANDLE_PANNING);
    // Use the same cursor that GET_SURROUNDING reports for a selection.
    const CharacterIndex cursor = impl.GetLogicalCursorPosition();
    if(count == 0u || cursor > count)
    {
      return false;
    }

    // Check the signed IME offset before converting to a character index.
    const int64_t start = isDeletingPreEdit ? eventData->mPreEditStartPosition : static_cast<int64_t>(cursor) + cursorOffset;
    CharacterRun  deletion;
    if(start >= 0 && start + numberOfCharacters <= count)
    {
      deletion = {static_cast<CharacterIndex>(start), static_cast<Length>(numberOfCharacters)};
    }
    else
    {
      // Some IMEs clear all with a sentinel or with the UTF-8 byte length from the start.
      const bool clearAll = numberOfCharacters == INT_MAX &&
                            (cursorOffset == -INT_MAX / 2 || cursorOffset == INT_MIN / 2);
      const bool byteLength = start == 0 &&
                              static_cast<Length>(numberOfCharacters) == GetNumberOfUtf8Bytes(currentText.Begin(), count);
      if(isDeletingPreEdit || (!clearAll && !byteLength))
      {
        return false;
      }
      deletion = {0u, count};
    }

    if(impl.HasValidReplacementSource())
    {
      const CharacterRun normalized = ReplacementEditNormalizer::NormalizeDeletion(impl.GetReplacementSourceSnapshot().runs, deletion, count);
      if(isDeletingPreEdit && (normalized.characterIndex != deletion.characterIndex ||
                               normalized.numberOfCharacters != deletion.numberOfCharacters))
      {
        return false;
      }
      deletion = normalized;
    }

    // Both keys and the IME may delete a single adjacent character. Never
    // expand explicit composition ranges, distant requests or partial edits.
    if(!selecting && !isDeletingPreEdit && !eventData->mPreEditFlag && deletion.numberOfCharacters == 1u &&
       (cursorOffset == 0 || cursorOffset == -1) && impl.HasCurrentMapping(*model))
    {
      const CharacterIndex index  = deletion.characterIndex;
      const Script         script = logicalModel->GetScript(index);
      const GlyphIndex     glyph  = visualModel->mCharactersToGlyph[index];
      if(IsOneOfEmojiScripts(script))
      {
        const auto cluster = RetrieveClusteredCharactersOfCharacterIndex(visualModel, logicalModel, index);
        if(cluster.numberOfCharacters > 1u &&
           ((cursorOffset == 0 && cluster.characterIndex == index) || (cursorOffset == -1 && cluster.GetEndCharacterIndex() == index)) &&
           CanExpandDeletion(impl, cluster))
        {
          deletion = cluster;
        }
      }
      else if(cursorOffset == 0 && HasLigatureMustBreak(script) && glyph < visualModel->mGlyphs.Count() &&
              visualModel->mGlyphsToCharacters[glyph] == index && visualModel->mCharactersPerGlyph[glyph] == 2u &&
              count - index >= 2u && TextAbstraction::IsCombiningDiacriticalMarks(currentText[index + 1u]) &&
              CanExpandDeletion(impl, {index, 2u}))
      {
        deletion.numberOfCharacters = 2u;
      }
    }

    CharacterIndex  cursorIndex    = deletion.characterIndex;
    const Length    length         = deletion.numberOfCharacters;
    TextUpdateInfo& textUpdateInfo = impl.mTextUpdateInfo;
    if(cursorIndex < count && length != 0u && length <= count - cursorIndex && length <= INT_MAX)
    {
      if(Layout::Engine::SINGLE_LINE_BOX == impl.mLayoutEngine.GetLayout())
      {
        textUpdateInfo.SetFullUpdate(count - length);
      }
      else
      {
        textUpdateInfo.AccumulateEdit(cursorIndex, length, 0u);
      }

      // Update the input style and remove the text's style before removing the text.

      if(UPDATE_INPUT_STYLE == type)
      {
        Ui::Integration::Text::InputStyle& eventDataInputStyle = eventData->mInputStyle;

        // Keep a copy of the current input style.
        Ui::Integration::Text::InputStyle currentInputStyle;
        currentInputStyle.Copy(eventDataInputStyle);

        // Set first the default input style.
        impl.RetrieveDefaultInputStyle(eventDataInputStyle);

        // Update the input style.
        logicalModel->RetrieveStyle(cursorIndex, eventDataInputStyle);

        // Compare if the input style has changed.
        const bool hasInputStyleChanged = !currentInputStyle.Equal(eventDataInputStyle);

        if(hasInputStyleChanged)
        {
          const Ui::Integration::Text::InputStyle::Mask styleChangedMask = currentInputStyle.GetInputStyleChangeMask(eventDataInputStyle);
          // Queue the input style changed signal.
          eventData->mInputStyleChangedQueue.PushBack(styleChangedMask);
        }
      }

      if(length == count)
      {
        impl.ClearPreEditFlag();
        if(!isDeletingPreEdit)
        {
          textUpdateInfo.mNumberOfCharactersToAdd = 0;
        }
      }

      // Updates the text style runs by removing characters. Runs with no characters are removed.
      impl.PrepareEditableTextEdit(cursorIndex, length, 0u);
      logicalModel->UpdateTextStyleRuns(cursorIndex, -static_cast<int>(length));

      if(!isDeletingPreEdit && impl.mEditableControlInterface)
      {
        std::string utf8;
        Utf32ToUtf8(currentText.Begin() + cursorIndex, length, utf8);
        impl.mEditableControlInterface->TextDeleted(cursorIndex, length, utf8);
      }

      auto first = currentText.Begin() + cursorIndex;
      currentText.Erase(first, first + length);

      if(nullptr != impl.mEditableControlInterface)
      {
        impl.mEditableControlInterface->CursorPositionChanged(previousCursorIndex, cursorIndex);
      }

      // Cursor position retreat
      previousCursorIndex = cursorIndex;
      if(selecting)
      {
        // The selection refers to the old text. Collapse it before the next IME request.
        impl.SetTextSelectionRange(&cursorIndex, &cursorIndex);
      }
      else
      {
        eventData->CollapseSelection();
      }

      eventData->mScrollAfterDelete = true;

      if(EventData::INACTIVE == eventData->mState)
      {
        impl.ChangeState(EventData::EDITING);
      }

      DALI_LOG_INFO(gLogFilter, Debug::General, "Controller::RemoveText %p removed %u\n", &controller,
                    length);
      return true;
    }
  }

  return false;
}

bool Controller::TextUpdater::RemoveSelectedText(Controller& controller)
{
  bool textRemoved(false);

  Controller::Impl& impl = *controller.mImpl;

  if(EventData::SELECTING == impl.mEventData->mState)
  {
    std::string removedString;
    uint32_t    oldSelStart = impl.mEventData->mLeftSelectionPosition;
    uint32_t    oldSelEnd   = impl.mEventData->mRightSelectionPosition;

    impl.RetrieveSelection(removedString, true);

    if(!removedString.empty())
    {
      textRemoved = true;
      impl.ChangeState(EventData::EDITING);

      if(impl.mSelectableControlInterface != nullptr)
      {
        impl.mSelectableControlInterface->SelectionChanged(
          oldSelStart, oldSelEnd, impl.mEventData->mPrimaryCursorPosition, impl.mEventData->mPrimaryCursorPosition);
      }
    }
  }

  return textRemoved;
}

void Controller::TextUpdater::ResetText(Controller& controller)
{
  Controller::Impl& impl         = *controller.mImpl;
  LogicalModelPtr&  logicalModel = impl.mModel->mLogicalModel;

  const bool hadReplacementData = impl.HasReplacementData();
  if(hadReplacementData)
  {
    impl.InvalidateReplacementRenderState();
  }
  impl.ClearEndEllipsisResult();

  EventData* eventData = impl.mEventData;
  if(nullptr != eventData)
  {
    // If popup shown then hide it by switching to Editing state
    const bool selecting = eventData->mState == EventData::SELECTING || eventData->mState == EventData::SELECTION_HANDLE_PANNING;
    if(selecting || (EventData::EDITING_WITH_POPUP == eventData->mState) ||
       (EventData::EDITING_WITH_GRAB_HANDLE == eventData->mState) ||
       (EventData::EDITING_WITH_PASTE_POPUP == eventData->mState))
    {
      if(impl.mSelectableControlInterface && selecting)
      {
        impl.mSelectableControlInterface->SelectionChanged(
          eventData->mLeftSelectionPosition, eventData->mRightSelectionPosition, eventData->mPrimaryCursorPosition,
          eventData->mPrimaryCursorPosition);
      }

      impl.ChangeState(EventData::EDITING);
    }
  }

  // Reset buffers.
  logicalModel->mText.Clear();

  // A source mutation invalidates every sync/async placement and image visual.
  if(hadReplacementData)
  {
    impl.ClearReplacementData();
  }
  // Reset the anchors buffer.
  logicalModel->ClearAnchors();

  // We have cleared everything including the placeholder-text
  impl.PlaceholderCleared();

  impl.mTextUpdateInfo.mCharacterIndex             = 0u;
  impl.mTextUpdateInfo.mNumberOfCharactersToRemove = impl.mTextUpdateInfo.mPreviousNumberOfCharacters;
  impl.mTextUpdateInfo.mNumberOfCharactersToAdd    = 0u;

  // Clear any previous text.
  impl.mTextUpdateInfo.mClearAll = true;

  // The natural size needs to be re-calculated.
  impl.mRecalculateNaturalSize    = true;
  impl.mRecalculateLayoutSize     = true;
  impl.mRecalculateHeightForWidth = true;

  // The text direction needs to be updated.
  impl.mUpdateTextDirection = true;

  // Apply modifications to the model
  impl.mOperationsPending = ALL_OPERATIONS;
}

} // namespace Text

} // namespace Ui

} //namespace DALI_NAMESPACE
