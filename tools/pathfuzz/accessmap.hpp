#ifndef ACCESSMAP_HPP
#define ACCESSMAP_HPP
#include <cstdint>
#include <vector>
#include "point.hpp"
class AccessMap {
    std::vector<uint8_t> m_data; Point m_size;
public:
    explicit AccessMap(Point size) : m_data(size.x*size.y,0), m_size(size) {}
    uint8_t& operator()(int32_t x, int32_t y) { return m_data[x * m_size.y + y]; }
    uint8_t operator()(int32_t x, int32_t y) const { return m_data[x * m_size.y + y]; }
    Point GetSize() const { return m_size; }
    AccessMap& GetMap() { return *this; }
};
#endif
