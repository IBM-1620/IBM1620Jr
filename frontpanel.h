//======================================================================================================================
//
//  frontpanel.h - front panel thread
//
//  IBM 1620 Jr Project, Computer History Museum, 2017-2027
//
//  To recreate the experience (visual, auditory, tactile, visceral) of running historic software on a 1960s-era
//  computer.
//
//    Dave Babcock  - project lead, simulator, firmware, software, website
//   David Brock    - CHM sponsor
//   Steve Casner   - hardware, software
//     Joe Fredrick - hardware, firmware
//    Paul Kimpel   - simulator, website
//     Len Shustek  - CHM advisor
//     Dag Spicer   - CHM advisor
//   David Wise     - IBM 1620 expert
//
//======================================================================================================================

#ifndef FRONTPANEL_H_
#define FRONTPANEL_H_

#include "defines.h"

// Function declarations
void StartFrontPanel(void);
void SetTestMode(int mode);
void StopFrontPanel(void);

#endif /* FRONTPANEL_H_ */
