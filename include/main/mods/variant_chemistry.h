#ifndef __MODS_VARIANT_CHEMISTRY_H_
#define __MODS_VARIANT_CHEMISTRY_H_

// Gives copies and color variants of a character good chemistry with each other, or takes it away again, whichever
// MOD_CHEMISTRY and MOD_DUPLICATES ask for. Call it after the setting may have changed and before teams are picked.
void mods_updateVariantChemistry(void);

// Call it when the game has just read its table of characters again, as it does after each match.
void mods_onChemistryLoaded(void);

#endif // !__MODS_VARIANT_CHEMISTRY_H_
