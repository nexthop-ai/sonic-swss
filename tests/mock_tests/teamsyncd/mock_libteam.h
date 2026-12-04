// Copyright 2026 Nexthop Systems Inc. All rights reserved.
// This software is proprietary and confidential. Unauthorized use, distribution, or modification is strictly prohibited.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace mock_libteam
{
    struct Port
    {
        uint32_t ifindex;
        std::string ifname;
        bool enabled;
        bool link_up;
    };

    /* The team device's port list as libteam would report it */
    extern std::vector<Port> ports;

    /* Team devices present in the kernel, by name, as if_nametoindex() reports them */
    extern std::map<std::string, unsigned int> kernel_links;

    /* Change handlers registered and not yet unregistered */
    extern int registeredHandlers;
}
