#pragma once
// Generated from motion/scabbard.py. Pass pose frame, not controller age.
namespace ki_motion {
constexpr unsigned mask(int clip,int frame) noexcept {
    switch(clip){
    case 1: return frame < 16 ? 4u : frame < 23 ? 9u : 3u;
    case 2: return frame < 26 ? 3u : frame < 41 ? 9u : 4u;
    case 3: return frame < 26 ? 3u : frame < 41 ? 9u : 4u;
    case 213: return frame < 144 ? 3u : frame < 150 ? 9u : 4u;
    case 247: return 4u;
    case 248: return 4u;
    case 249: return frame < 16 ? 3u : frame < 20 ? 9u : 4u;
    case 250: return 4u;
    case 251: return frame < 9 ? 4u : frame < 14 ? 9u : 3u;
    case 252: return frame < 16 ? 4u : frame < 24 ? 9u : 3u;
    case 253: return 4u;
    case 292: return frame < 144 ? 3u : frame < 150 ? 9u : 4u;
    case 295: return frame < 101 ? 3u : frame < 105 ? 9u : 4u;
    default: return 3u;
    }
}
} // namespace ki_motion
