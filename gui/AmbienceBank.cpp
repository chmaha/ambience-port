#include "AmbienceGui.hpp"
#include "Banks.hpp"

namespace ambience
{

namespace
{
#include "generated/title_ambience.inc"
#include "generated/bank_ambience.inc"

const TitleData kTitle = { kTitleOff, kTitleNum, kTitleW, kTitleY0, kTitleY1, kTitleEdges, kTitleCap };
const Bank kBank = { kBankPrograms, kBankNumPrograms, kBankCats, kBankNumCats, &kTitle,
                     "based on Smartelectronix Ambience by Magnus Jonsson", 21, 1, nullptr, nullptr };
}

const Bank& ambienceBank() { return kBank; }

}
