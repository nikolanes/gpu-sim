#include "packet.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>


uint64_t slice_end(const TensorTransfer& transfer) {
    if (transfer.length_bytes > std::numeric_limits<uint64_t>::max() - transfer.offset_bytes) {
        throw std::overflow_error("Tensor byte range overflows");
    }
    return transfer.offset_bytes + transfer.length_bytes;
}


void Packet::validate() const {
    if (size_bytes == 0 || payload_bytes > size_bytes) {
        throw std::invalid_argument("Invalid packet wire or payload size");
    }
    if (!transfer) return;

    const auto& t = *transfer;
    if (type != PacketType::Data) {
        throw std::invalid_argument("Only data packets can carry tensor sequences");
    }
    const uint64_t end = slice_end(t);
    if (payload_bytes == 0 || tensor_offset_bytes < t.offset_bytes ||
        tensor_offset_bytes >= end || payload_bytes > end - tensor_offset_bytes) {
        throw std::invalid_argument("Packet payload outside tensor slice");
    }
}

TensorPacketizer::TensorPacketizer(NodeId src, NodeId dst, FlowId flow_id,
                                   const TensorTransfer& transfer, uint32_t max_payload_bytes,
                                   uint32_t extra_bytes)
    : packet_template_{.src = src, .dst = dst, .flow_id = flow_id,
                       .transfer = std::make_shared<const TensorTransfer>(transfer)},
      max_payload_(max_payload_bytes), extra_bytes_(extra_bytes) {


    if (max_payload_ == 0) {
        throw std::invalid_argument("Maximum packet payload must be positive");
    }

    slice_end(transfer); 

    if (max_payload_ > std::numeric_limits<uint32_t>::max() - extra_bytes_) {
        throw std::overflow_error("Packet wire size overflows");
    }

}


Packet TensorPacketizer::packet(uint64_t index) const {

    if (index >= no_of_packets_total()) {
        throw std::out_of_range("Packet index outside tensor transfer");
    }

    const uint64_t start = index * max_payload_;

    Packet pkt = packet_template_;
    const uint64_t remaining = pkt.transfer->length_bytes - start;

    pkt.seq_num = index;
    pkt.payload_bytes = static_cast<uint32_t>(std::min<uint64_t>(remaining, max_payload_));

    pkt.size_bytes = pkt.payload_bytes + extra_bytes_;
    pkt.tensor_offset_bytes = pkt.transfer->offset_bytes + start;

    return pkt;
}
