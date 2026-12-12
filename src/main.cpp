#include "sim/simulator.hpp"
#include <memory>

int main() {
    Topology topology;

    LinkConfig config{
        1'000'000'000ULL, // 1 Gbps
        20'000,           // 20 us propagation
        1'000             // 1000-byte buffer
    };

    NodeId a = topology.add_node(make_unique<Node>(NodeType::GPU));
    NodeId sw = topology.add_node(make_unique<Node>(NodeType::EdgeSwitch));
    NodeId b = topology.add_node(make_unique<Node>(NodeType::GPU));

    LinkId link = topology.add_link(a, sw, config);
    topology.add_link(sw, b, config);

    Simulator sim(topology);

    for (int i = 0; i < 3; i++) {
        PacketId packet = sim.add_packet({a, b, 1000});
        sim.enqueue_packet(link, packet);
    }

    sim.run();
}