#include <sstream>
#include "letterbox.hpp"

std::string Letterbox::json() const {
    std::ostringstream os;
    os << "{";
    os << "\"pressure\" : " << pressure << ",";
    os << "\"humidity\" : " << humidity << ",";
    os << "\"lux\" : "      << lux << ",";
    os << "\"temperature\" : " << primaryTemp << ",";
    os << "\"temp2\" : "    << temp2 << ",";
    os << "\"temp3\" : "    << temp3 ;
    os << "}";
    return os.str();
}
