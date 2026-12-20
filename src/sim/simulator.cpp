#include "simulator.hpp"

#include <limits>
#include <stdexcept>
#include <utility>

Simulator::Simulator(Topology& topology)
    : topology(topology),
      link_states(topology.link_count()),
      router(topology),
      endpoints(topology.node_count())
      {}

Endpoint& Simulator::endpoint(NodeId id) {
    auto& ep = endpoints.at(id);
    if (!ep) {
        throw std::runtime_error("No endpoint");
    }
    return *ep;
}

void Simulator::add_event(Event event) {
    if (event.time_ns < now_ns) {
        throw std::invalid_argument("Event cannot be before now");
    }
    event.sequence = next_sequence++;
    event_heap.push(event);
}

void Simulator::run() {
    while (!event_heap.empty()) {
        const Event event = event_heap.top();
        event_heap.pop();
        now_ns = event.time_ns;
        handle_event(event);
    }
}

void Simulator::send_packet(Packet p) {
    const LinkId first = router.next_hop(p.src, p.dst, p.flow_id);
    const PacketId id = add_packet(std::move(p));
    enqueue_packet(first, id);
}

PacketId Simulator::add_packet(Packet p) {

    p.validate();

    const PacketId id = next_packet_id++;
    packets.emplace(id, PacketEntry{std::move(p)});
    return id;
}

void Simulator::enqueue_packet(LinkId link_id, PacketId packet_id) {
    if (link_id >= topology.link_count()) {
        throw std::invalid_argument("Invalid link id");
    }
    auto it = packets.find(packet_id);
    if (it == packets.end()) {
        throw std::invalid_argument("Invalid packet id");
    }
    if (it->second.enqueued) {
        throw std::logic_error("Packet already enqueued");
    }
    it->second.enqueued = true;
    enqueue_on_link(link_id, packet_id);
}

void Simulator::enqueue_on_link(LinkId link_id, PacketId packet_id) {

    auto& state = link_states.at(link_id);
    if (!state.busy) {
        start_transmission(link_id, packet_id);
        return;
    }

    const auto capacity = topology.link(link_id).config.buffer_capacity_bytes;
    const auto bytes = packet(packet_id).size_bytes;

    if (state.buffer_size > capacity || bytes > capacity - state.buffer_size) {
        // buffer overflow
        state.dropped_packets++;
        packets.erase(packet_id);
        return;
    }

    state.buffer.push(packet_id);
    state.buffer_size += bytes;
}

void Simulator::start_transmission(LinkId link_id, PacketId packet_id) {

    auto& state = link_states.at(link_id);
    if (state.busy) {
        throw std::logic_error("Link busy");
    }

    const auto bw = topology.link(link_id).config.bandwidth_bps;
    if (bw == 0) {
        throw std::invalid_argument("Bandwidth cant be 0");
    }

    const uint64_t bits = packet(packet_id).size_bytes * 8ULL;
    if (bits > std::numeric_limits<uint64_t>::max() / 1'000'000'000ULL) {
        throw std::overflow_error("Packet too large for time calc");
    }
    const uint64_t nbits = bits * 1'000'000'000ULL;
    const SimTime time = (nbits / bw) + (nbits % bw != 0);

    if (now_ns > UINT64_MAX - time) {
        throw std::overflow_error("Time overflow");
    }

    add_event({now_ns + time, 
                0, 
                EventType::TransmissionFinished, 
                link_id, 
                packet_id});
    state.busy = true;
}

void Simulator::handle_transmission_finished(const Event& event) {

    const LinkId link_id = event.target_id;
    const auto& link = topology.link(link_id);

    auto& state = link_states.at(link_id);

    if (link.config.propagation_ns > UINT64_MAX - now_ns) {
        throw std::overflow_error("Time overflow");
    }

    add_event({now_ns + link.config.propagation_ns, 0, EventType::PacketArrived,
               link.dst, event.packet_id});

    state.busy = false;
    if (!state.buffer.empty()) {
        const PacketId next = state.buffer.front();
        state.buffer.pop();
        state.buffer_size -= packet(next).size_bytes;
        start_transmission(link_id, next);
    }

    const auto& transmitted = packet(event.packet_id);

    state.delivered_packets++;

    std::cout << "packet id " << event.packet_id
              << " finished transmission at time " << event.time_ns << '\n';
}

void Simulator::handle_packet_arrived(const Event& event) {
    const PacketId id = event.packet_id;
    const NodeId node = event.target_id;
    const auto& p = packet(id);

    if (node == p.dst) {

        auto pkt_deliv = packets.extract(id);
        delivered_packets++;

        std::cout << "packet id " << id << " arrived at time " << event.time_ns<< " dest node " << node << '\n';

        auto& endp = endpoints.at(node);
        if (endp) {
            endp->on_packet(pkt_deliv.mapped().value, *this);
        }
        return;
    }

    const LinkId next = router.next_hop(node, p.dst, p.flow_id);
    std::cout << "packet id " << id << " forwarded via link " << next << '\n';
    enqueue_on_link(next, id);
}

void Simulator::handle_event(const Event& event) {

    switch (event.type) {

        case EventType::TransmissionFinished:
            handle_transmission_finished(event);
            break;

        case EventType::PacketArrived:
            handle_packet_arrived(event);
            break;
    }
}
