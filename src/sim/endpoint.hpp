#pragma once

#include "../src/network/packet.hpp"
#include "simulator.hpp"

class Endpoint {
public:
    virtual void on_packet(const Packet& packet, Simulator& sim) = 0;
    virtual ~Endpoint() = default;
};