#include "head_link.h"
#include "log.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netdb.h>
#include <netinet/ip.h>
#include <sys/socket.h>
#include <unistd.h>

namespace
{
constexpr int kDscpAf41 = 34 << 2;
}

HeadLink::~HeadLink()
{
	Close();
}

bool HeadLink::Open(const std::string &host, int port)
{
	Close();
	if(host.empty() || port <= 0 || port > 65535)
		return false;

	addrinfo hints{};
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_DGRAM;
	addrinfo *found = nullptr;
	if(getaddrinfo(host.c_str(), nullptr, &hints, &found) != 0 || !found)
	{
		LOGW("Head link: cannot resolve %s", host.c_str());
		return false;
	}
	std::memcpy(&target_, found->ai_addr, sizeof(target_));
	freeaddrinfo(found);
	target_.sin_port = htons(static_cast<uint16_t>(port));

	const int fd = socket(AF_INET, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
	if(fd < 0)
	{
		LOGW("Head link: socket failed, errno %d", errno);
		return false;
	}
	setsockopt(fd, IPPROTO_IP, IP_TOS, &kDscpAf41, sizeof(kDscpAf41));
	sequence_ = 0;
	fd_.store(fd);
	LOGI("Head link: sending head pose to %s:%d", host.c_str(), port);
	return true;
}

void HeadLink::Close()
{
	const int fd = fd_.exchange(-1);
	if(fd >= 0)
		close(fd);
}

void HeadLink::Send(int64_t display_time_ns, const float orientation[4], const float position[3])
{
	const int fd = fd_.load();
	if(fd < 0)
		return;

	HeadPacket packet{};
	std::memcpy(packet.magic, "QHP1", 4);
	packet.sequence = sequence_++;
	packet.display_time_ns = display_time_ns;
	std::memcpy(packet.orientation, orientation, sizeof(packet.orientation));
	std::memcpy(packet.position, position, sizeof(packet.position));
	packet.flags = recenter_.exchange(false) ? kHeadFlagRecenter : 0u;
	sendto(fd, &packet, sizeof(packet), 0, reinterpret_cast<const sockaddr *>(&target_),
			sizeof(target_));
}
