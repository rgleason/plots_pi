#include <wx/wx.h>

#include "ocpn_plugin.h"
#include "PlaybackCheck.h"

static double Distance(double lat0, double lon0, double lat1, double lon1)
{
    double brg, dist;
    DistanceBearingMercator_Plugin(lat0, lon0, lat1, lon1, &brg, &dist);
    return dist;
}

void PlaybackCheck::Start(double lat, double lon, time_t now)
{
    m_start = now;
    m_lat0 = lat, m_lon0 = lon;
    m_path = m_sog = 0;
    m_count = 0;
}

void PlaybackCheck::Position(double lat, double lon, double sog, time_t now)
{
    const int period = 10, pause = 30; // seconds
    const double slowest = 2; // knots, below it the position is too inaccurate

    if(!(sog >= 0)) // also when it is not a number
        return;

    if(!m_last || now < m_last || now - m_last > pause) {
        m_wrong = m_right = 0;
        m_warn = false;
        Start(lat, lon, now);
    } else {
        m_path += Distance(lat, lon, m_lat, m_lon);
        m_sog += sog;
        m_count++;
    }
    m_lat = lat, m_lon = lon;
    m_last = now;

    if(now - m_start < period || !m_count)
        return;

    // A turn makes the straight distance shorter, and an inaccurate position makes
    // the path longer. So neither of them looks like a wrong playback speed.
    const double speed = m_sog / m_count;
    const double expected = speed * (now - m_start) / 3600;
    const double straight = Distance(lat, lon, m_lat0, m_lon0);
    const bool wrong = speed >= slowest &&
        (straight > 1.5*expected || m_path < .6*expected);

    // one wrong period can be a jump: the recording was moved or started again
    if(wrong) {
        m_right = 0;
        if(++m_wrong >= 3)
            m_warn = true;
    } else {
        m_wrong = 0;
        if(++m_right >= 2)
            m_warn = false;
    }
    Start(lat, lon, now);
}

bool PlaybackCheck::Warn(time_t now) const
{
    return m_warn && now - m_last <= 30;
}
