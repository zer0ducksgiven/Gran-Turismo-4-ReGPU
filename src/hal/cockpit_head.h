// The driver's head in the cockpit view (docs/COCKPIT.md, "Head movement"), and how the steering wheel before it is eased.
// The head rides on springs: pushed outward in corners, forward under braking and up and down by the road, it leans and
// looks a little into the corner. Stepped with the race, and between two steps for each picture. Not in VR: the head is the
// player's own there. gt4.ini cockpit_head: percent of it, 0 none.
#pragma once

struct HeadPose
{
    float right = 0, up = 0, ahead = 0;  // metres, from where the seat has it
    float yaw = 0, pitch = 0, roll = 0;  // degrees: to the right, up, the right ear down
    float look = 0; // degrees to the right: into the corner (cockpit_look), with the rest off too
    float fast = 0; // 0 standing to 1 at 250 km/h, eased (cockpit_speed_fov)
};
HeadPose HeadNow(); // the picture's being drawn (the game's thread); all 0 in VR, or with cockpit_head = 0
void HeadReset();   // another car, or a race begun again

// A steering wheel's turn (radians) led to where the steering is, without a jump or a jerk: a driver's arms, not a servo
class WheelEase
{
public:
    float To(float want, float dt); // dt: seconds since the last
    void Reset() { m_set = false; }

private:
    float m_at = 0, m_speed = 0;
    bool m_set = false;
};
