<<<<<<< HEAD
=======
#include <cerrno>
#include <cstddef>
#include <cstring>
#include <team.h>
#include "mock_libteam.h"

namespace mock_libteam
{
    std::vector<Port> ports;
    std::map<std::string, unsigned int> kernel_links;
    int registeredHandlers;
}

using mock_libteam::Port;
using mock_libteam::ports;

static Port *findPort(uint32_t ifindex)
{
    for (auto &port : ports)
    {
        if (port.ifindex == ifindex)
        {
            return &port;
        }
    }
    return nullptr;
}

>>>>>>> 16634248 (NOS-23898: [teamsyncd] unregister the change handler when LAG init fails (#1988))
extern "C"
{

#include <cstddef>
#include <team.h>

int team_change_handler_register(team_handle*, const team_change_handler*, void*)
{
    mock_libteam::registeredHandlers++;
    return 0;
}

void team_change_handler_unregister(team_handle*, const team_change_handler*, void*)
{
    mock_libteam::registeredHandlers--;
}

team_port* team_get_next_port(team_handle*, team_port*)
{
    return nullptr;
}

}
