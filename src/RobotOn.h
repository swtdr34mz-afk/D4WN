#pragma once
/* true while the robot (Robot.h) uses D4WN: nothing goes out then - no bug report, no picture to Discord, no browser */
inline bool& robotOn() { static bool on = false; return on; }
