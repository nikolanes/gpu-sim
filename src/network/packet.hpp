#pragma once

#include "router.hpp"

#include <cstdint>
#include <memory>


enum class PacketType : uint8_t { 
    Data, 
    Ack 
};

enum class TensorKind : uint8_t {
    Parameter, 
    ParameterGradient,
    Activation, 
    ActivationGradient, 
    Other
};

enum class Communication : uint8_t {
    P2P,
    Broadcast, 
    Reduce, 
    AllReduce, 
    AllGather
};

struct TensorTransfer {

    uint64_t transfer_id{};
    uint64_t operation_id{};    

    uint64_t tensor_id{};
    uint64_t offset_bytes{};    
    uint64_t length_bytes{};

    uint64_t iteration{};
    uint32_t microbatch{};
    uint32_t layer{};

    TensorKind kind{TensorKind::Other};
    Communication communication{Communication::P2P};
};

struct Packet {

    NodeId src{};
    NodeId dst{};
    uint32_t size_bytes{};  
    FlowId flow_id{};
    uint64_t seq_num{}; 
    PacketType type{PacketType::Data};

    //uint8_t priority{};

    uint32_t payload_bytes{type == PacketType::Data ? size_bytes : 0};
    uint64_t tensor_offset_bytes{}; // absolute position in bytes where this packet starts in the tensor
    std::shared_ptr<const TensorTransfer> transfer{};

    void validate() const;
};


class TensorPacketizer {
public:
    TensorPacketizer(NodeId src, NodeId dst, FlowId flow_id, const TensorTransfer& transfer,
                     uint32_t max_payload_bytes, uint32_t extra_bytes = 0);

    uint64_t no_of_packets_total() const {
        const uint64_t bytes = packet_template_.transfer->length_bytes;
        return bytes / max_payload_ + (bytes % max_payload_ != 0);
    }

    Packet packet(uint64_t index) const;

private:
    Packet packet_template_; 
    uint32_t max_payload_;
    uint32_t extra_bytes_;
};