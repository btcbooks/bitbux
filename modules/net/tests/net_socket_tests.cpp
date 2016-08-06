#include "harness.h"

#include <string.h>
#include <string>

#include "net_address.h"
#include "net_select_set.h"
#include "net_socket.h"
#include "net_test_util.h"

namespace {

const int SHORT_WAIT_MS = 50;
const size_t BULK_SIZE = 200000;

// Connected pair of sockets on the loopback interface.
struct CSocketPair {
    CSocket m_listener;
    CSocket m_client;
    CSocket m_server;
    CService m_bound;
    CService m_clientSeenByServer;
};

bool OpenPair(CSocketPair& pair) {
    if (!NetTestListen(pair.m_listener, pair.m_bound)) {
        return false;
    }
    if (!pair.m_client.Connect(pair.m_bound, NET_TEST_IO_TIMEOUT_MS)) {
        return false;
    }
    if (pair.m_listener.WaitReadable(NET_TEST_IO_TIMEOUT_MS) != 1) {
        return false;
    }
    return pair.m_listener.Accept(pair.m_server, pair.m_clientSeenByServer);
}

void ClosePair(CSocketPair& pair) {
    pair.m_client.Close();
    pair.m_server.Close();
    pair.m_listener.Close();
}

}

BB_TEST(net_socket_invalid_by_default) {
    CSocket s;
    BB_CHECK(!s.IsValid());
    BB_CHECK(s.Fd() == SOCKET_INVALID);

    unsigned char byte = 0;
    BB_CHECK(s.Send(&byte, 1) == -1);
    BB_CHECK(s.Recv(&byte, 1) == -1);
    BB_CHECK(s.WaitReadable(0) == -1);
    BB_CHECK(s.WaitWritable(0) == -1);
    BB_CHECK(!s.SendAll(&byte, 1, SHORT_WAIT_MS));
    BB_CHECK(!s.RecvAll(&byte, 1, SHORT_WAIT_MS));
    BB_CHECK(!s.SetNonBlocking(true));
    BB_CHECK(!s.SetReuseAddress());
    BB_CHECK(!s.SetNoDelay());

    CSocket out;
    CService peer;
    BB_CHECK(!s.Accept(out, peer));
    BB_CHECK(!out.IsValid());

    // Closing an unopened socket does nothing.
    s.Close();
    BB_CHECK(!s.IsValid());
    BB_CHECK(!CSocket::LastError().empty());
}

BB_TEST(net_socket_select_set_rejects_bad_descriptors) {
    BB_CHECK(!SelectableDescriptor(-1));
    BB_CHECK(SelectableDescriptor(0));

    CSelectSet fds;
    BB_CHECK(!fds.AddRead(-1));
    BB_CHECK(!fds.AddWrite(-1));
    BB_CHECK(!fds.IsReadable(-1));
    BB_CHECK(!fds.IsWritable(-1));
    // An empty set just waits out the timeout.
    BB_CHECK(fds.Wait(1) == 0);
}

BB_TEST(net_socket_loopback_exchange) {
    CSocketPair pair;
    BB_CHECK(OpenPair(pair));
    if (!pair.m_server.IsValid()) {
        ClosePair(pair);
        return;
    }
    BB_CHECK(pair.m_listener.IsValid());
    BB_CHECK(pair.m_client.IsValid());
    BB_CHECK(pair.m_client.Fd() != pair.m_server.Fd());
    BB_CHECK_EQUAL_STR(pair.m_clientSeenByServer.ToStringIp(), "127.0.0.1");
    BB_CHECK(pair.m_clientSeenByServer.m_port != 0);
    BB_CHECK(pair.m_clientSeenByServer.m_port != pair.m_bound.m_port);
    BB_CHECK(pair.m_client.SetNoDelay());

    // Nothing was sent yet.
    BB_CHECK(pair.m_server.WaitReadable(SHORT_WAIT_MS) == 0);
    BB_CHECK(pair.m_client.WaitWritable(NET_TEST_IO_TIMEOUT_MS) == 1);

    const char* question = "anyone there?";
    const char* answer = "present";
    size_t questionLen = strlen(question);
    size_t answerLen = strlen(answer);
    unsigned char buffer[64];

    BB_CHECK(pair.m_client.SendAll((const unsigned char*)question, questionLen,
                                   NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(pair.m_server.WaitReadable(NET_TEST_IO_TIMEOUT_MS) == 1);
    memset(buffer, 0, sizeof(buffer));
    BB_CHECK(pair.m_server.RecvAll(buffer, questionLen, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(memcmp(buffer, question, questionLen) == 0);

    BB_CHECK(pair.m_server.SendAll((const unsigned char*)answer, answerLen,
                                   NET_TEST_IO_TIMEOUT_MS));
    memset(buffer, 0, sizeof(buffer));
    BB_CHECK(pair.m_client.RecvAll(buffer, answerLen, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(memcmp(buffer, answer, answerLen) == 0);

    // Asking for more than was sent runs into the timeout.
    BB_CHECK(!pair.m_client.RecvAll(buffer, 1, SHORT_WAIT_MS));

    ClosePair(pair);
    BB_CHECK(!pair.m_client.IsValid());
    BB_CHECK(!pair.m_server.IsValid());
    BB_CHECK(!pair.m_listener.IsValid());
}

BB_TEST(net_socket_nonblocking_recv_would_block) {
    CSocketPair pair;
    BB_CHECK(OpenPair(pair));
    if (!pair.m_server.IsValid()) {
        ClosePair(pair);
        return;
    }
    BB_CHECK(pair.m_server.SetNonBlocking(true));
    unsigned char byte = 0;
    // No data pending: the call reports "try again" instead of blocking.
    BB_CHECK(pair.m_server.Recv(&byte, 1) == -2);

    unsigned char sent = 0x5a;
    BB_CHECK(pair.m_client.Send(&sent, 1) == 1);
    BB_CHECK(pair.m_server.WaitReadable(NET_TEST_IO_TIMEOUT_MS) == 1);
    BB_CHECK(pair.m_server.Recv(&byte, 1) == 1);
    BB_CHECK(byte == sent);

    BB_CHECK(pair.m_server.SetNonBlocking(false));
    ClosePair(pair);
}

BB_TEST(net_socket_peer_close_detected) {
    CSocketPair pair;
    BB_CHECK(OpenPair(pair));
    if (!pair.m_server.IsValid()) {
        ClosePair(pair);
        return;
    }
    pair.m_client.Close();

    // End of stream makes the socket readable and Recv return 0.
    BB_CHECK(pair.m_server.WaitReadable(NET_TEST_IO_TIMEOUT_MS) == 1);
    unsigned char byte = 0;
    BB_CHECK(pair.m_server.Recv(&byte, 1) == 0);
    BB_CHECK(!pair.m_server.RecvAll(&byte, 1, SHORT_WAIT_MS));
    ClosePair(pair);
}

BB_TEST(net_socket_bulk_transfer_nonblocking_sender) {
    CSocketPair pair;
    BB_CHECK(OpenPair(pair));
    if (!pair.m_server.IsValid()) {
        ClosePair(pair);
        return;
    }
    ByteVec out(BULK_SIZE);
    for (size_t i = 0; i < out.size(); i++) {
        out[i] = (unsigned char)(i * 31 + (i >> 8));
    }
    ByteVec in(BULK_SIZE);

    // More than the socket buffers hold: sender and receiver take turns.
    BB_CHECK(pair.m_client.SetNonBlocking(true));
    BB_CHECK(pair.m_server.SetNonBlocking(true));
    size_t sent = 0;
    size_t received = 0;
    bool failed = false;
    while (received < BULK_SIZE && !failed) {
        if (sent < BULK_SIZE) {
            int n = pair.m_client.Send(&out[sent], BULK_SIZE - sent);
            if (n > 0) {
                sent += (size_t)n;
            } else if (n == -1) {
                failed = true;
            }
        }
        int ready = pair.m_server.WaitReadable(NET_TEST_IO_TIMEOUT_MS);
        if (ready != 1) {
            failed = true;
        } else {
            int n = pair.m_server.Recv(&in[received], BULK_SIZE - received);
            if (n > 0) {
                received += (size_t)n;
            } else if (n != -2) {
                failed = true;
            }
        }
    }
    BB_CHECK(!failed);
    BB_CHECK(sent == BULK_SIZE);
    BB_CHECK(received == BULK_SIZE);
    BB_CHECK(in == out);
    ClosePair(pair);
}

BB_TEST(net_socket_listen_conflict_and_reuse) {
    CSocket first;
    CService bound;
    BB_CHECK(NetTestListen(first, bound));
    if (!first.IsValid()) {
        return;
    }

    // The port is taken while the first listener lives.
    CSocket second;
    BB_CHECK(!second.Listen(bound));
    BB_CHECK(!second.IsValid());

    // A socket object that is already open cannot be opened again.
    BB_CHECK(!first.Listen(bound));
    BB_CHECK(first.IsValid());
    BB_CHECK(!first.Connect(bound, SHORT_WAIT_MS));
    BB_CHECK(first.IsValid());

    // No connection is waiting.
    BB_CHECK(first.WaitReadable(SHORT_WAIT_MS) == 0);

    first.Close();
    BB_CHECK(second.Listen(bound));
    second.Close();
}

BB_TEST(net_socket_connect_refused) {
    // Find a port, then free it again: nobody listens there afterwards.
    CSocket listener;
    CService bound;
    BB_CHECK(NetTestListen(listener, bound));
    listener.Close();

    CSocket client;
    BB_CHECK(!client.Connect(bound, NET_TEST_IO_TIMEOUT_MS));
    BB_CHECK(!client.IsValid());
}
// fix miner policy check
