// FILE HEADER
#include <dali-ui-foundation/internal/text/characters-helper-functions.h>

// INTERNAL INCLUDES
#include <dali-ui-foundation/internal/text/emoji-helper.h>

namespace DALI_NAMESPACE
{
namespace Ui
{
namespace Text
{
CharacterRun RetrieveClusteredCharactersOfCharacterIndex(const VisualModelPtr&  visualModel,
                                                         const LogicalModelPtr& logicalModel,
                                                         const CharacterIndex&  characterIndex)
{
  const CharacterRun singleCharacter{characterIndex, 1u};
  const auto&        charactersToGlyph  = visualModel->mCharactersToGlyph;
  const auto&        charactersPerGlyph = visualModel->mCharactersPerGlyph;
  const auto&        glyphsToCharacters = visualModel->mGlyphsToCharacters;
  if(characterIndex >= charactersToGlyph.Count())
  {
    return singleCharacter;
  }

  GlyphIndex glyphIndex = charactersToGlyph[characterIndex];
  if(glyphIndex >= charactersPerGlyph.Count())
  {
    return singleCharacter;
  }

  if(charactersPerGlyph[glyphIndex] > 1u && HasLigatureMustBreak(logicalModel->GetScript(characterIndex)))
  {
    return singleCharacter;
  }

  // In a multi-glyph cluster only the last glyph carries the character count.
  while(charactersPerGlyph[glyphIndex] == 0u)
  {
    if(++glyphIndex >= charactersPerGlyph.Count())
    {
      return singleCharacter;
    }
  }
  if(glyphIndex >= glyphsToCharacters.Count())
  {
    return singleCharacter;
  }

  const CharacterIndex first  = glyphsToCharacters[glyphIndex];
  const Length         length = charactersPerGlyph[glyphIndex];
  if(first > characterIndex || characterIndex - first >= length || length > charactersToGlyph.Count() - first)
  {
    return singleCharacter;
  }
  return {first, length};
}

} // namespace Text

} // namespace Ui

} //namespace DALI_NAMESPACE
