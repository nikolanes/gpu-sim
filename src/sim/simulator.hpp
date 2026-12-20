#pragma once
#include "event.hpp"
#include "../network/topology.hpp"
#include "../network/router.hpp"
#include "../network/packet.hpp"
#include "rdma.hpp"

#include "endpoint.hpp"

#include <iostream>
#include <deque>
#include <limits>
#include <unordered_map>


struct LinkState {
    queue<PacketId> buffer;
    uint64_t buffer_size{};
    bool busy{};

    uint64_t dropped_packets{};
    uint64_t delivered_packets{};
};

class Simulator {
public:
    explicit Simulator(Topology& topology);

    const SimTime now() const {
        return now_ns;
    }

    const Packet& packet(PacketId id) const { return packets.at(id).value; }
    //std::size_t active_packet_count() const { return packets.size(); }

    //void schedule(Event event);
    void run();

    PacketId add_packet(Packet p);
    void enqueue_packet(LinkId link_id, PacketId packet_id);
    void send_packet(Packet packet);

    LinkState& link_state(LinkId id) {
        return link_states.at(id);
    }

    const uint64_t& delivered_packets_count() const { return delivered_packets; }

    FlowId get_flow_id() { return flow_count++; }

    Endpoint& endpoint(NodeId id);

    void register_endpoint(NodeId id, unique_ptr<Endpoint> ep) { endpoints.at(id) = std::move(ep); }

private:

    struct PacketEntry {
        Packet value;
        bool enqueued{};  
    };
    unordered_map<PacketId, PacketEntry> packets;
    PacketId next_packet_id{};


    Topology& topology;
    SimTime now_ns{};
    uint64_t next_sequence{};

    uint64_t delivered_packets{};

    vector<LinkState> link_states;

    Router router;

    priority_queue<Event, vector<Event>, EventCompare> event_heap;

    vector<unique_ptr<Endpoint>> endpoints;
    FlowId flow_count{};

    void handle_event(const Event& event);
    void start_transmission(LinkId link_id, PacketId packet_id);
    void handle_transmission_finished(const Event& event);
    void handle_packet_arrived(const Event& event);
    void add_event(Event event);
    void enqueue_on_link(LinkId link_id, PacketId packet_id);



};
