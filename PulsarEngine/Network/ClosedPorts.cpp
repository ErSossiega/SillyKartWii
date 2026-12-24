#include <kamek.hpp>


struct SocketAddress {
    u8 size, family;
    u16 port;
    u32 ip;
};
extern "C" s32 recvfrom(s32 socket, void* buffer, s32 size, s32 flags, SocketAddress* from, s32* fromSize);

namespace Pulsar {
namespace Network {

static s32 ReceiveFrom(s32 socket, void* buffer, s32 size, s32 flags, SocketAddress* from, s32* fromSize) {
    from->port = 0;
    from->ip = 0;
    return recvfrom(socket, buffer, size, flags, from, fromSize);
}
kmCall(0x8010cf24, ReceiveFrom);

}
}
