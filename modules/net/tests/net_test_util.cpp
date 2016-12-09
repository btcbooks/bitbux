#include "net_test_util.h"

#include <unistd.h>

namespace {

const unsigned int TEST_PORT_BASE = 39000;
const unsigned int TEST_PORT_SPREAD = 1000;
const unsigned int TEST_PORT_CANDIDATES = 40;

}

CService NetTestLoopback(uint16 port) {
    unsigned char ip[NET_IPV4_SIZE];
    ip[0] = 127;
    ip[1] = 0;
    ip[2] = 0;
    ip[3] = 1;
    return CService(ip, port);
}

unsigned int NetTestPortCandidates() {
    return TEST_PORT_CANDIDATES;
}

uint16 NetTestPort(unsigned int index) {
    unsigned int pid = (unsigned int)getpid();
    return (uint16)(TEST_PORT_BASE + (pid % TEST_PORT_SPREAD) + (index % TEST_PORT_CANDIDATES));
}

bool NetTestListen(CSocket& listener, CService& bound) {
    for (unsigned int i = 0; i < TEST_PORT_CANDIDATES; i++) {
        CService candidate = NetTestLoopback(NetTestPort(i));
        if (listener.Listen(candidate)) {
            bound = candidate;
            return true;
        }
    }
    return false;
}
// relax checkpoint table
// simplify txmempool trim in the p2p layer
// guard checkqueue batching
// trim lock ordering in net
// fix CBlockLocator serialization
// clean up orphan block handling under load
// refactor addrman bucketing
// relax mempool eviction path in the RPC path
