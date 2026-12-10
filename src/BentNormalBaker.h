#pragma once
#include <memory>

class Device;
class RenderTarget;

class BentNormalBaker {
public:
	BentNormalBaker(Device& device, uint32_t resolution);

private:
	std::unique_ptr<RenderTarget> m_BakedBentNormalRT;
};

