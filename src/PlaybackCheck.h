// Finds out whether the positions come from a recording that is played faster or
// slower than it was made: the boat then moves another distance than its speed
// over ground tells.

#ifndef PLAYBACKCHECK_H
#define PLAYBACKCHECK_H

#include <time.h>

class PlaybackCheck
{
public:
    // knots and degrees, with the time of the computer
    void Position(double lat, double lon, double sog, time_t now);

    // for about half a minute the distance was wrong
    bool Warn(time_t now) const;

private:
    void Start(double lat, double lon, time_t now);

    // the ten seconds or so that are measured now
    time_t m_start = 0, m_last = 0;
    double m_lat0 = 0, m_lon0 = 0, m_lat = 0, m_lon = 0;
    double m_path = 0, m_sog = 0;
    int m_count = 0;

    int m_wrong = 0, m_right = 0;
    bool m_warn = false;
};

#endif
