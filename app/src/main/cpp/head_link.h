#pragma once

#include <atomic>
#include <cstdint>
#include <netinet/in.h>
#include <string>

struct HeadPacket
{
	char magic[4];
	uint32_t sequence;
	int64_t display_time_ns;
	float orientation[4];
	float position[3];
	uint32_t flags;
};

static_assert(sizeof(HeadPacket) == 48, "HeadPacket is the wire format");

constexpr uint32_t kHeadFlagRecenter = 1u;

class HeadLink
{
public:
	~HeadLink();

	bool Open(const std::string &host, int port);
	void Close();
	bool IsOpen() const { return fd_.load() >= 0; }
	void RequestRecenter() { recenter_ = true; }
	void Send(int64_t display_time_ns, const float orientation[4], const float position[3]);

private:
	std::atomic<int> fd_{-1};
	std::atomic<bool> recenter_{false};
	sockaddr_in target_{};
	uint32_t sequence_ = 0;
};
