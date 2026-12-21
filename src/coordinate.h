#ifndef COORDINATE_H
#define COORDINATE_H

// A position in the WORLD MODEL: (lat,lon), (0,0) is the centre of the world (MapSpheroid in mapmodel.h).
struct coordinate
{
    coordinate(int lat,int lon)
    {
        this->lat = lat;
        this->lon = lon;
    }
    int lat;
    int lon;

    // Overload the == operator
    bool operator==(const coordinate& c) const
    {
        return lat == c.lat && lon == c.lon;
    }

    // Overload the != operator
    bool operator!=(const coordinate& c) const
    {
        return lat != c.lat || lon != c.lon;
    }
};

// A position in the MAP SCREEN MODEL: the World Model shifted by the view offset, so (0,0) is where the
// map is centred on the screen (MapSpheroid::worldToMap()/mapToWorld()).
// @NOTE: A different type from coordinate ON PURPOSE: mixing the two models does not compile.
struct MapScreenCoordinate
{
    MapScreenCoordinate(int lat,int lon)
    {
        this->lat = lat;
        this->lon = lon;
    }
    int lat;
    int lon;
};

// Extend the coordinate class to include a hash function
namespace std
{
    template <>
    struct hash<coordinate>
    {
        std::size_t operator()(const coordinate& c) const
        {
            return std::hash<int>()(c.lat) ^ std::hash<int>()(c.lon);
        }
    };
}

#endif // COORDINATE_H
