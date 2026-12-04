#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <system_error>

#include "gtest/gtest.h"
#define protected public
#define private public
#include "teamsync.h"
#undef protected
#undef private
#include "mock_table.h"

namespace teamsync_test
{
    void setTeamSyncSuccessMocks();
    void resetTeamSyncMocks();
<<<<<<< HEAD
=======
    extern std::map<std::string, std::string> teamdctlStateItems;
    extern int teamdctlError;
    extern bool teamdctlAllocFails;
    extern int teamdctlConfigError;
    extern int teamdctlLive;
    int teamInitCalls();
>>>>>>> 16634248 (NOS-23898: [teamsyncd] unregister the change handler when LAG init fails (#1988))
}

namespace teamsyncd_ut
{
    struct TeamSyncdTest : public ::testing::Test
    {
        std::shared_ptr<swss::DBConnector> m_config_db;
        std::shared_ptr<swss::DBConnector> m_app_db;
        std::shared_ptr<swss::DBConnector> m_state_db;

        std::shared_ptr<swss::Table> m_stateWarmRestartTable;

        void SetUp() override
        {
            testing_db::reset();
            teamsync_test::setTeamSyncSuccessMocks();
            m_config_db = std::make_shared<swss::DBConnector>("CONFIG_DB", 0);
            m_app_db = std::make_shared<swss::DBConnector>("APPL_DB", 0);
            m_state_db = std::make_shared<swss::DBConnector>("STATE_DB", 0);
        }

        void TearDown() override
        {
            teamsync_test::resetTeamSyncMocks();
            testing_db::reset();
<<<<<<< HEAD
=======
            mock_libteam::ports.clear();
            mock_libteam::kernel_links.clear();
            mock_libteam::registeredHandlers = 0;
        }

        void sendNewLink(swss::TeamSync &sync, const std::string &name, int ifindex,
                         unsigned int mtu = 9100)
        {
            struct rtnl_link *link = rtnl_link_alloc();
            rtnl_link_set_name(link, name.c_str());
            rtnl_link_set_ifindex(link, ifindex);
            rtnl_link_set_type(link, "team");
            rtnl_link_set_flags(link, IFF_UP | IFF_LOWER_UP);
            rtnl_link_set_mtu(link, mtu);
            sync.onMsg(RTM_NEWLINK, reinterpret_cast<struct nl_object *>(link));
            rtnl_link_put(link);
        }

        bool appLagExists(const std::string &lagName)
        {
            std::vector<swss::FieldValueTuple> fvs;
            return swss::Table(m_app_db.get(), APP_LAG_TABLE_NAME).get(lagName, fvs);
        }

        std::string appLagField(const std::string &lagName, const std::string &field)
        {
            std::string value;
            swss::Table(m_app_db.get(), APP_LAG_TABLE_NAME).hget(lagName, field, value);
            return value;
        }

        bool stateLagExists(const std::string &lagName)
        {
            std::vector<swss::FieldValueTuple> fvs;
            return swss::Table(m_state_db.get(), STATE_LAG_TABLE_NAME).get(lagName, fvs);
        }

        std::string memberStatus(const std::string &key)
        {
            std::string status;
            swss::Table(m_app_db.get(), APP_LAG_MEMBER_TABLE_NAME).hget(key, "status", status);
            return status;
        }

        void setDistributing(const std::string &member, const std::string &value)
        {
            teamsync_test::teamdctlStateItems["ports." + member + ".runner.distributing"] = value;
>>>>>>> 16634248 (NOS-23898: [teamsyncd] unregister the change handler when LAG init fails (#1988))
        }
    };

    TEST_F(TeamSyncdTest, testAddingLagOnWarmBootSetsStateDbFlag)
    {
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        swss::Table stateLagTable(m_state_db.get(), STATE_LAG_TABLE_NAME);

        sync.m_warmstart = true;

        const bool admin_state = true;
        const bool oper_state = true;
        const int if_index = 1;
        const unsigned int mtu = 1500;
        const char* lag_name = "PortChannel1";
        sync.addLag(lag_name, if_index, admin_state, oper_state, mtu);

        std::string okValue;
        const bool found = stateLagTable.hget(lag_name, "state", okValue);
        ASSERT_TRUE(found);
        ASSERT_EQ(okValue, "ok");
    }
<<<<<<< HEAD
=======

    TEST_F(TeamSyncdTest, testLinkDownMemberIsDisabled)
    {
        setDistributing("Ethernet0", "true");
        mock_libteam::ports = {{10, "Ethernet0", true, false}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, true, 1500);

        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");
    }

    /* No items yet (the kernel's add-time enable), then distributing true, then false */
    TEST_F(TeamSyncdTest, testMemberFollowsTeamdDistributing)
    {
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, true, 1500);
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");

        /* teamd's answer changed with no team event; the null Select must not see the LAG */
        setDistributing("Ethernet0", "true");
        sync.m_selectablesToAdd.clear();
        sync.periodic();
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");

        setDistributing("Ethernet0", "false");
        sync.m_teamSelectables["PortChannel1"]->onChange();
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");
    }

    /* Coupled mode: a fallback member is enabled in the kernel without ever
     * advertising Distributing */
    TEST_F(TeamSyncdTest, testFallbackMemberIsEnabled)
    {
        setDistributing("Ethernet0", "false");
        teamsync_test::teamdctlStateItems["ports.Ethernet0.runner.state"] = "fallback";
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, true, 1500);

        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");
    }

    TEST_F(TeamSyncdTest, testTeamdNotAnsweringTrustsKernelBit)
    {
        setDistributing("Ethernet0", "false");
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, true, 1500);
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");

        auto lag = sync.m_teamSelectables["PortChannel1"];
        teamsync_test::teamdctlError = -ETIMEDOUT;
        lag->onChange();
        EXPECT_FALSE(lag->m_teamdConnected);
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");

        lag->onChange();
        EXPECT_FALSE(lag->m_teamdConnected);
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");

        teamsync_test::teamdctlError = 0;
        lag->onChange();
        EXPECT_TRUE(lag->m_teamdConnected);
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");
    }

    /* A static LAG's loadbalance runner has no distributing item; its kernel
     * bit is the decision. */
    TEST_F(TeamSyncdTest, testLoadbalanceMemberTrustsKernelBit)
    {
        teamsync_test::teamdctlStateItems["setup.runner_name"] = "loadbalance";
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, true, 1500);

        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");
    }

    TEST_F(TeamSyncdTest, testLagOperDownForcesMemberDisabled)
    {
        setDistributing("Ethernet0", "true");
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sync.addLag("PortChannel1", 4, true, false, 1500);

        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "disabled");
    }

    TEST_F(TeamSyncdTest, testNewLinkForDeletedDeviceIsSkipped)
    {
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sendNewLink(sync, "PortChannel1", 4);

        EXPECT_FALSE(appLagExists("PortChannel1"));
        EXPECT_FALSE(stateLagExists("PortChannel1"));
        EXPECT_EQ(sync.m_teamSelectables.count("PortChannel1"), 0);
        EXPECT_EQ(teamsync_test::teamInitCalls(), 0);
    }

    TEST_F(TeamSyncdTest, testNewLinkForRecreatedDeviceUsesCurrentIfindex)
    {
        mock_libteam::kernel_links = {{"PortChannel1", 9}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);

        sendNewLink(sync, "PortChannel1", 4);
        EXPECT_FALSE(appLagExists("PortChannel1"));
        EXPECT_EQ(sync.m_teamSelectables.count("PortChannel1"), 0);
        EXPECT_EQ(teamsync_test::teamInitCalls(), 0);

        sendNewLink(sync, "PortChannel1", 9);
        EXPECT_EQ(teamsync_test::teamInitCalls(), 1);
        EXPECT_TRUE(appLagExists("PortChannel1"));
        EXPECT_TRUE(stateLagExists("PortChannel1"));
        ASSERT_EQ(sync.m_teamSelectables.count("PortChannel1"), 1);
        EXPECT_EQ(sync.m_teamSelectables["PortChannel1"]->m_ifindex, 9);
    }

    TEST_F(TeamSyncdTest, testNewLinkForLiveDeviceAddsLag)
    {
        mock_libteam::kernel_links = {{"PortChannel1", 4}};
        mock_libteam::ports = {{10, "Ethernet0", true, true}};
        setDistributing("Ethernet0", "true");
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sendNewLink(sync, "PortChannel1", 4);

        EXPECT_EQ(teamsync_test::teamInitCalls(), 1);
        EXPECT_TRUE(appLagExists("PortChannel1"));
        EXPECT_TRUE(stateLagExists("PortChannel1"));
        EXPECT_EQ(memberStatus("PortChannel1:Ethernet0"), "enabled");
    }

    TEST_F(TeamSyncdTest, testStaleNewLinkLeavesTrackedLagUntouched)
    {
        mock_libteam::kernel_links = {{"PortChannel1", 4}};
        swss::TeamSync sync(m_app_db.get(), m_state_db.get(), nullptr);
        sendNewLink(sync, "PortChannel1", 4);
        ASSERT_EQ(teamsync_test::teamInitCalls(), 1);
        ASSERT_EQ(appLagField("PortChannel1", "mtu"), "9100");

        /* PortChannel1 recreated as ifindex 9; a late NEWLINK for 4 must not reach addLag() */
        mock_libteam::kernel_links = {{"PortChannel1", 9}};
        sendNewLink(sync, "PortChannel1", 4, 1500);

        EXPECT_EQ(teamsync_test::teamInitCalls(), 1);
        EXPECT_EQ(appLagField("PortChannel1", "mtu"), "9100");
        EXPECT_EQ(sync.m_teamSelectables["PortChannel1"]->mtu, 9100u);
    }

    /* Every failed init attempt must release its change handler and teamdctl handle */
    static void expectInitFailureReleasesHandlers()
    {
        int handlers = mock_libteam::registeredHandlers;
        int teamdctls = teamsync_test::teamdctlLive;
        mock_libteam::kernel_links = {{"PortChannel1", 4}};
        EXPECT_THROW(swss::TeamSync::TeamPortSync("PortChannel1", 4, nullptr), std::system_error);
        EXPECT_EQ(teamsync_test::teamInitCalls(), 3);
        EXPECT_EQ(mock_libteam::registeredHandlers, handlers);
        EXPECT_EQ(teamsync_test::teamdctlLive, teamdctls);
    }

    TEST_F(TeamSyncdTest, testTeamdctlAllocFailureUnregistersChangeHandler)
    {
        teamsync_test::teamdctlAllocFails = true;
        expectInitFailureReleasesHandlers();
    }

    TEST_F(TeamSyncdTest, testTeamdctlConnectFailureUnregistersChangeHandler)
    {
        teamsync_test::teamdctlError = -ECONNREFUSED;
        expectInitFailureReleasesHandlers();
    }

    TEST_F(TeamSyncdTest, testTeamdConfigFailureUnregistersChangeHandler)
    {
        teamsync_test::teamdctlConfigError = -EIO;
        expectInitFailureReleasesHandlers();
    }

    TEST_F(TeamSyncdTest, testDestructorReleasesHandlers)
    {
        int handlers = mock_libteam::registeredHandlers;
        int teamdctls = teamsync_test::teamdctlLive;
        mock_libteam::kernel_links = {{"PortChannel1", 4}};
        {
            swss::TeamSync::TeamPortSync lag("PortChannel1", 4, nullptr);
            EXPECT_EQ(mock_libteam::registeredHandlers, handlers + 1);
            EXPECT_EQ(teamsync_test::teamdctlLive, teamdctls + 1);
        }
        EXPECT_EQ(mock_libteam::registeredHandlers, handlers);
        EXPECT_EQ(teamsync_test::teamdctlLive, teamdctls);
    }
>>>>>>> 16634248 (NOS-23898: [teamsyncd] unregister the change handler when LAG init fails (#1988))
}
