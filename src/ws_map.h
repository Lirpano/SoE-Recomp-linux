#ifndef SOE_WS_MAP_H
#define SOE_WS_MAP_H

/* Fill the widescreen side areas from the game's own map. Call once per
 * frame, after the guest has run and before the frame is drawn. */
void SoeWidescreenApply(void);

/* Blank the side columns the renderer left unwritten (rooms too narrow to
 * widen on a side). Call after the frame is drawn. */
void SoeWidescreenBlankUnused(void);

#endif
