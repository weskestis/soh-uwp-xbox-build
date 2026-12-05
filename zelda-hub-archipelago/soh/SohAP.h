#pragma once
#ifdef __cplusplus
extern "C" {
#endif
// Returns -1 for a local game, 0 for an incomplete slot, 1 for a prepared AP seed.
int SohAP_Prepare(void);
void SohAP_BindNewFile(void);
void SohAP_Frame(void);
void SohAP_Goal(void);
#ifdef __cplusplus
}
#endif
