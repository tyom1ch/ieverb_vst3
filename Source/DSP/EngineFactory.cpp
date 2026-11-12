#include "ReverbEngine.h"

namespace irx
{
std::unique_ptr<ReverbEngine> createRoom();
std::unique_ptr<ReverbEngine> createHall();
std::unique_ptr<ReverbEngine> createPlate();
std::unique_ptr<ReverbEngine> createVintage();
std::unique_ptr<ReverbEngine> createShimmer();
std::unique_ptr<ReverbEngine> createInfinite();
std::unique_ptr<ReverbEngine> createAmbient();
std::unique_ptr<ReverbEngine> createExperimental();

std::unique_ptr<ReverbEngine> createEngine (Algorithm a)
{
    switch (a) {
        case Algorithm::room:         return createRoom();
        case Algorithm::hall:         return createHall();
        case Algorithm::plate:        return createPlate();
        case Algorithm::vintage:      return createVintage();
        case Algorithm::shimmer:      return createShimmer();
        case Algorithm::infinite:     return createInfinite();
        case Algorithm::ambient:      return createAmbient();
        case Algorithm::experimental: return createExperimental();
    }
    return createHall();
}

const char* algorithmName (Algorithm a) noexcept
{
    static constexpr const char* names[] { "Room", "Hall", "Plate", "Vintage", "Shimmer", "Infinite", "Ambient", "Experimental" };
    return names[static_cast<int> (a)];
}

const char* algorithmSlug (Algorithm a) noexcept
{
    static constexpr const char* slugs[] { "room", "hall", "plate", "vintage", "shimmer", "infinite", "ambient", "experimental" };
    return slugs[static_cast<int> (a)];
}
}
