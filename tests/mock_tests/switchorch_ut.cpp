#define private public // make Directory::m_values available to clean it.
#include "directory.h"
#undef private
#define protected public
#include "orch.h"
#undef protected
#include "ut_helper.h"
#define private public
#include "switchorch.h"
#undef private
#include "mock_orchagent_main.h"
#include "mock_table.h"
#include "mock_response_publisher.h"
<<<<<<< HEAD
#include "switchorch.h"
=======
#include "mock_sai_capability_wrap.h"
>>>>>>> 0fd97eec (NOS-25629: [switchorch] Treat a repeated ASIC sensors poller enable as a no-op (#2184))

extern void on_switch_asic_sdk_health_event(sai_object_id_t switch_id,
                                            sai_switch_asic_sdk_health_severity_t severity,
                                            sai_timespec_t timestamp,
                                            sai_switch_asic_sdk_health_category_t category,
                                            sai_switch_health_data_t data,
                                            const sai_u8_list_t description);

namespace switchorch_test
{
    using namespace std;

    sai_switch_api_t ut_sai_switch_api;
    sai_switch_api_t *pold_sai_switch_api;

    shared_ptr<swss::DBConnector> m_app_db;
    shared_ptr<swss::DBConnector> m_config_db;
    shared_ptr<swss::DBConnector> m_state_db;

    sai_switch_attr_t _ut_stub_asic_sdk_health_event_attribute_to_check;
    bool _ut_stub_asic_sdk_health_event_check_all;
    uint32_t _ut_stub_asic_sdk_health_event_call_count;
    map<sai_switch_attr_t, set<sai_switch_asic_sdk_health_category_t>> _ut_stub_asic_sdk_health_event_category_sets;
    set<sai_switch_asic_sdk_health_category_t> _ut_stub_asic_sdk_health_event_passed_categories;

    bool _ut_reg_event_unsupported;

    bool _ut_create_switch_tunnel_called;
    bool _ut_create_switch_tunnel_has_security_attr;

    sai_status_t _ut_stub_create_switch_tunnel(
        _Out_ sai_object_id_t *switch_tunnel_id,
        _In_ sai_object_id_t switch_id,
        _In_ uint32_t attr_count,
        _In_ const sai_attribute_t *attr_list)
    {
        *switch_tunnel_id = 0x5678;
        _ut_create_switch_tunnel_called = true;
        _ut_create_switch_tunnel_has_security_attr = false;
        for (uint32_t i = 0; i < attr_count; i++)
        {
            if (attr_list[i].id == SAI_SWITCH_TUNNEL_ATTR_VXLAN_UDP_SPORT_SECURITY)
            {
                _ut_create_switch_tunnel_has_security_attr = true;
            }
        }
        return SAI_STATUS_SUCCESS;
    }

    // Last value set for each VxLAN switch attribute, and the vendor default the
    // get stub reports for SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC.
    map<sai_attr_id_t, sai_attribute_t> _ut_vxlan_switch_attrs_set;
    // Number of sets of each VxLAN switch attribute, and an attribute whose next
    // set fails once with a retryable status (-1 for none).
    map<sai_attr_id_t, int> _ut_vxlan_switch_attr_set_count;
    int _ut_vxlan_switch_attr_fail_once;
    bool _ut_vxlan_router_mac_get_fails;
    const swss::MacAddress _ut_vxlan_router_mac_default("00:aa:bb:cc:dd:ee");
    sai_object_id_t _ut_removed_switch_tunnel;
    int _ut_remove_switch_tunnel_count;

    sai_status_t _ut_stub_remove_switch_tunnel(_In_ sai_object_id_t switch_tunnel_id)
    {
        _ut_removed_switch_tunnel = switch_tunnel_id;
        _ut_remove_switch_tunnel_count++;
        return SAI_STATUS_SUCCESS;
    }

    sai_status_t _ut_stub_set_switch_tunnel_attribute(
        _In_ sai_object_id_t switch_tunnel_id,
        _In_ const sai_attribute_t *attr)
    {
        return SAI_STATUS_SUCCESS;
    }

    sai_status_t _ut_stub_sai_set_switch_attribute(
        _In_ sai_object_id_t switch_id,
        _In_ const sai_attribute_t *attr)
    {
        switch (attr[0].id)
        {
        case SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT:
        case SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC:
            _ut_vxlan_switch_attr_set_count[attr[0].id]++;
            if (_ut_vxlan_switch_attr_fail_once == static_cast<int>(attr[0].id))
            {
                _ut_vxlan_switch_attr_fail_once = -1;
                return SAI_STATUS_INSUFFICIENT_RESOURCES;
            }
            _ut_vxlan_switch_attrs_set[attr[0].id] = attr[0];
            return SAI_STATUS_SUCCESS;
        case SAI_SWITCH_ATTR_SWITCH_ASIC_SDK_HEALTH_EVENT_NOTIFY:
            if (_ut_reg_event_unsupported)
            {
                return SAI_STATUS_NOT_IMPLEMENTED;
            }
            break;
        case SAI_SWITCH_ATTR_REG_FATAL_SWITCH_ASIC_SDK_HEALTH_CATEGORY:
        case SAI_SWITCH_ATTR_REG_WARNING_SWITCH_ASIC_SDK_HEALTH_CATEGORY:
        case SAI_SWITCH_ATTR_REG_NOTICE_SWITCH_ASIC_SDK_HEALTH_CATEGORY:
            if (_ut_stub_asic_sdk_health_event_check_all)
            {
                _ut_stub_asic_sdk_health_event_call_count++;
                auto *passed_category_list = reinterpret_cast<sai_switch_asic_sdk_health_category_t*>(attr[0].value.s32list.list);
                _ut_stub_asic_sdk_health_event_category_sets[(sai_switch_attr_t)attr[0].id] = set<sai_switch_asic_sdk_health_category_t>(passed_category_list, passed_category_list + attr[0].value.s32list.count);
            }
            return SAI_STATUS_SUCCESS;
        default:
            break;
        }
        return pold_sai_switch_api->set_switch_attribute(switch_id, attr);
    }

    sai_status_t _ut_stub_sai_get_switch_attribute(
        _In_ sai_object_id_t switch_id,
        _In_ uint32_t attr_count,
        _Inout_ sai_attribute_t *attr_list)
    {
        if (attr_count == 1 && attr_list[0].id == SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC)
        {
            if (_ut_vxlan_router_mac_get_fails)
            {
                return SAI_STATUS_NOT_SUPPORTED;
            }
            memcpy(attr_list[0].value.mac, _ut_vxlan_router_mac_default.getMac(), sizeof(sai_mac_t));
            return SAI_STATUS_SUCCESS;
        }
        return pold_sai_switch_api->get_switch_attribute(switch_id, attr_count, attr_list);
    }

    void _hook_sai_apis()
    {
        ut_sai_switch_api = *sai_switch_api;
        pold_sai_switch_api = sai_switch_api;
        ut_sai_switch_api.set_switch_attribute = _ut_stub_sai_set_switch_attribute;
        ut_sai_switch_api.create_switch_tunnel = _ut_stub_create_switch_tunnel;
        ut_sai_switch_api.set_switch_tunnel_attribute = _ut_stub_set_switch_tunnel_attribute;
        ut_sai_switch_api.remove_switch_tunnel = _ut_stub_remove_switch_tunnel;
        ut_sai_switch_api.get_switch_attribute = _ut_stub_sai_get_switch_attribute;
        sai_switch_api = &ut_sai_switch_api;
    }

    void _unhook_sai_apis()
    {
        sai_switch_api = pold_sai_switch_api;
    }

    struct SwitchOrchTest : public ::testing::Test
    {
        SwitchOrchTest()
        {
        }

        void SetUp() override
        {
            // Init switch and create dependencies
            m_app_db = make_shared<swss::DBConnector>("APPL_DB", 0);
            m_config_db = make_shared<swss::DBConnector>("CONFIG_DB", 0);
            m_state_db = make_shared<swss::DBConnector>("STATE_DB", 0);

            _ut_reg_event_unsupported = false;
            _ut_create_switch_tunnel_called = false;
            _ut_create_switch_tunnel_has_security_attr = false;
            _ut_vxlan_switch_attrs_set.clear();
            _ut_vxlan_switch_attr_set_count.clear();
            _ut_vxlan_switch_attr_fail_once = -1;
            _ut_vxlan_router_mac_get_fails = false;
            _ut_removed_switch_tunnel = SAI_NULL_OBJECT_ID;
            _ut_remove_switch_tunnel_count = 0;

            map<string, string> profile = {
                { "SAI_VS_SWITCH_TYPE", "SAI_VS_SWITCH_TYPE_BCM56850" },
                { "KV_DEVICE_MAC_ADDRESS", "20:03:04:05:06:00" }
            };

            ut_helper::initSaiApi(profile);

            sai_attribute_t attr;

            attr.id = SAI_SWITCH_ATTR_INIT_SWITCH;
            attr.value.booldata = true;

            auto status = sai_switch_api->create_switch(&gSwitchId, 1, &attr);
            ASSERT_EQ(status, SAI_STATUS_SUCCESS);
        }

        void initSwitchOrch()
        {
            TableConnector stateDbSwitchTable(m_state_db.get(), "SWITCH_CAPABILITY");
            TableConnector conf_asic_sensors(m_config_db.get(), CFG_ASIC_SENSORS_TABLE_NAME);
            TableConnector app_switch_table(m_app_db.get(),  APP_SWITCH_TABLE_NAME);
            TableConnector conf_suppress_asic_sdk_health_categories(m_config_db.get(), CFG_SUPPRESS_ASIC_SDK_HEALTH_EVENT_NAME);

            vector<TableConnector> switch_tables = {
                conf_asic_sensors,
                conf_suppress_asic_sdk_health_categories,
                app_switch_table
            };

            ASSERT_EQ(gSwitchOrch, nullptr);
            gSwitchOrch = new SwitchOrch(m_app_db.get(), switch_tables, stateDbSwitchTable);
        }

        void checkAsicSdkHealthEvent(const sai_timespec_t &timestamp, const string &expected_key="")
        {
            initSwitchOrch();

            sai_switch_health_data_t data;
            memset(&data, 0, sizeof(data));
            data.data_type = SAI_HEALTH_DATA_TYPE_GENERAL;
            vector<uint8_t> data_from_sai({100, 101, 115, 99, 114, 105, 112, 116, 105, 245, 111, 110, 245, 10, 123, 125, 100, 100});
            sai_u8_list_t description;
            description.list = data_from_sai.data();
            description.count = (uint32_t)(data_from_sai.size() - 2);
            on_switch_asic_sdk_health_event(gSwitchId,
                                            SAI_SWITCH_ASIC_SDK_HEALTH_SEVERITY_FATAL,
                                            timestamp,
                                            SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_FW,
                                            data,
                                            description);

            string key;
            if (expected_key.empty())
            {
                vector<string> keys;
                gSwitchOrch->m_asicSdkHealthEventTable->getKeys(keys);
                key = keys[0];
            }
            else
            {
                key = expected_key;
            }
            string value;
            gSwitchOrch->m_asicSdkHealthEventTable->hget(key, "category", value);
            ASSERT_EQ(value, "firmware");
            gSwitchOrch->m_asicSdkHealthEventTable->hget(key, "severity", value);
            ASSERT_EQ(value, "fatal");
            gSwitchOrch->m_asicSdkHealthEventTable->hget(key, "description", value);
            ASSERT_EQ(value, "description\n{}");
        }

        void TearDown() override
        {
            ::testing_db::reset();

            _ut_stub_asic_sdk_health_event_category_sets.clear();

            gDirectory.m_values.clear();

            delete gSwitchOrch;
            gSwitchOrch = nullptr;

            ut_helper::uninitSaiApi();
        }
    };

    TEST_F(SwitchOrchTest, SwitchOrchTestSuppressCategories)
    {
        Table suppressAsicSdkHealthEventTable = Table(m_config_db.get(), CFG_SUPPRESS_ASIC_SDK_HEALTH_EVENT_NAME);

        suppressAsicSdkHealthEventTable.set("fatal",
                                {
                                    {"max_events", "1000"}
                                });
        suppressAsicSdkHealthEventTable.set("warning",
                                {
                                    {"categories", "software,firmware,cpu_hw,asic_hw"}
                                });

        _ut_stub_asic_sdk_health_event_check_all = true;
        auto call_count = _ut_stub_asic_sdk_health_event_call_count;

        _hook_sai_apis();
        initSwitchOrch();

        vector<string> ts;
        std::deque<KeyOpFieldsValuesTuple> entries;
        set<sai_switch_asic_sdk_health_category_t> all_categories({
                SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_SW,
                SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_FW,
                SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_CPU_HW,
                SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_ASIC_HW});
        set<sai_switch_asic_sdk_health_category_t> empty_category;

        call_count += 2;
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_FATAL_SWITCH_ASIC_SDK_HEALTH_CATEGORY], all_categories);
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_WARNING_SWITCH_ASIC_SDK_HEALTH_CATEGORY], empty_category);
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_NOTICE_SWITCH_ASIC_SDK_HEALTH_CATEGORY], all_categories);

        // case: severity: fatal, operation: suppress all categories
        entries.push_back({"fatal", "SET",
                           {
                               {"categories", "software,firmware,cpu_hw,asic_hw"}
                           }});
        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(CFG_SUPPRESS_ASIC_SDK_HEALTH_EVENT_NAME));
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_FATAL_SWITCH_ASIC_SDK_HEALTH_CATEGORY], empty_category);
        call_count++;
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);

        // case: severity: warning, operation: suppress partial categories
        entries.push_back({"warning", "SET",
                           {
                               {"categories", "software,cpu_hw,invalid_category"}
                           }});
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_WARNING_SWITCH_ASIC_SDK_HEALTH_CATEGORY],
                  set<sai_switch_asic_sdk_health_category_t>({
                          SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_FW,
                          SAI_SWITCH_ASIC_SDK_HEALTH_CATEGORY_ASIC_HW}));
        call_count++;
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);

        // case: invalid severity, nothing changed (to satisfy coverate)
        entries.push_back({"warninga", "SET",
                           {
                               {"categories", "software,cpu_hw,asic_hw"}
                           }});
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();
        // No SAI API called
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);

        // case: severity: warning, operation: set max_events only, which means to remove suppress list
        entries.push_back({"warning", "SET",
                           {
                               {"max_events", "10"}
                           }});
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();
        call_count++;
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_WARNING_SWITCH_ASIC_SDK_HEALTH_CATEGORY], all_categories);

        // case: severity: notice, operation: suppress no category
        entries.push_back({"notice", "DEL", {}});
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_NOTICE_SWITCH_ASIC_SDK_HEALTH_CATEGORY], all_categories);
        call_count++;
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);

        _unhook_sai_apis();
    }

    TEST_F(SwitchOrchTest, SwitchOrchTestCheckCapability)
    {
        initSwitchOrch();

        string value;
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_ASIC_SDK_HEALTH_EVENT_CAPABLE, value);
        ASSERT_EQ(value, "true");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_FATAL_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "true");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_WARNING_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "true");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_NOTICE_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "true");

        // Test that mirror capabilities are also queried and stored
        // The actual values depend on the SAI implementation, but we can verify the entries exist
        bool ingress_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_INGRESS_MIRROR_CAPABLE, value);
        ASSERT_TRUE(ingress_exists);
        bool egress_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_EGRESS_MIRROR_CAPABLE, value);
        ASSERT_TRUE(egress_exists);

        // Test that sampled mirror capabilities are queried and stored
        bool ingress_sample_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_INGRESS_SAMPLE_MIRROR_CAPABLE, value);
        ASSERT_TRUE(ingress_sample_exists);
        bool egress_sample_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_EGRESS_SAMPLE_MIRROR_CAPABLE, value);
        ASSERT_TRUE(egress_sample_exists);
        bool truncation_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_SAMPLEPACKET_TRUNCATION_CAPABLE, value);
        ASSERT_TRUE(truncation_exists);
    }

    TEST_F(SwitchOrchTest, SwitchOrchTestCheckCapabilityUnsupported)
    {
        _ut_reg_event_unsupported = true;
        _ut_stub_asic_sdk_health_event_check_all = true;

        _hook_sai_apis();
        initSwitchOrch();

        string value;
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_ASIC_SDK_HEALTH_EVENT_CAPABLE, value);
        ASSERT_EQ(value, "false");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_FATAL_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "false");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_WARNING_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "false");
        gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_REG_NOTICE_ASIC_SDK_HEALTH_CATEGORY, value);
        ASSERT_EQ(value, "false");

        // Test that mirror capabilities are also queried and stored
        // The actual values depend on the SAI implementation, but we can verify the entries exist
        bool ingress_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_INGRESS_MIRROR_CAPABLE, value);
        ASSERT_TRUE(ingress_exists);
        bool egress_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_EGRESS_MIRROR_CAPABLE, value);
        ASSERT_TRUE(egress_exists);

        // Test that sampled mirror capabilities are queried and stored
        bool ingress_sample_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_INGRESS_SAMPLE_MIRROR_CAPABLE, value);
        ASSERT_TRUE(ingress_sample_exists);
        bool egress_sample_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_PORT_EGRESS_SAMPLE_MIRROR_CAPABLE, value);
        ASSERT_TRUE(egress_sample_exists);
        bool truncation_exists = gSwitchOrch->m_switchTable.hget("switch", SWITCH_CAPABILITY_TABLE_SAMPLEPACKET_TRUNCATION_CAPABLE, value);
        ASSERT_TRUE(truncation_exists);

        // case: unsupported severity. To satisfy coverage.
        vector<string> ts;
        std::deque<KeyOpFieldsValuesTuple> entries;
        Table suppressAsicSdkHealthEventTable = Table(m_config_db.get(), CFG_SUPPRESS_ASIC_SDK_HEALTH_EVENT_NAME);
        entries.push_back({"fatal", "SET",
                           {
                               {"categories", "software,firmware,cpu_hw,asic_hw"}
                           }});
        set<sai_switch_asic_sdk_health_category_t> empty_category;
        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(CFG_SUPPRESS_ASIC_SDK_HEALTH_EVENT_NAME));
        consumer->addToSync(entries);
        entries.clear();
        auto call_count = _ut_stub_asic_sdk_health_event_call_count;
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_category_sets[SAI_SWITCH_ATTR_REG_FATAL_SWITCH_ASIC_SDK_HEALTH_CATEGORY], empty_category);
        ASSERT_EQ(_ut_stub_asic_sdk_health_event_call_count, call_count);
    }

    TEST_F(SwitchOrchTest, SwitchOrchTestHandleEvent)
    {
        sai_timespec_t timestamp = {.tv_sec = 1701160447, .tv_nsec = 538710245};
        checkAsicSdkHealthEvent(timestamp, "2023-11-28 08:34:07");
    }

    TEST_F(SwitchOrchTest, SwitchOrchTestHandleEventInvalidTimeStamp)
    {
        sai_timespec_t timestamp = {.tv_sec = 172479515853275099, .tv_nsec = 538710245};
        checkAsicSdkHealthEvent(timestamp);
    }

    TEST_F(SwitchOrchTest, VxlanSportSecurityCapabilityCheck)
    {
        _hook_sai_apis();
        initSwitchOrch();

        std::deque<KeyOpFieldsValuesTuple> entries;
        entries.push_back({"switch", "SET",
                           {
                               {"vxlan_sport", "1024"}
                           }});
        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(APP_SWITCH_TABLE_NAME));
        consumer->addToSync(entries);
        entries.clear();
        static_cast<Orch *>(gSwitchOrch)->doTask();

        ASSERT_TRUE(_ut_create_switch_tunnel_called);
        ASSERT_TRUE(consumer->m_toSync.empty());

        _unhook_sai_apis();
    }
<<<<<<< HEAD
=======

    TEST_F(SwitchOrchTest, SwitchOrchTestSensorsPollerStatus)
    {
        _hook_sai_apis();
        initSwitchOrch();

        auto consumer = dynamic_cast<Consumer *>(
            gSwitchOrch->getExecutor(CFG_ASIC_SENSORS_TABLE_NAME)
        );

        std::deque<KeyOpFieldsValuesTuple> entries;

        // Repeated Enable
        entries.push_back({"ASIC_SENSORS_POLLER_STATUS", "SET",
                           {{"admin_status", "enable"}}});

        consumer->addToSync(entries);
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(gSwitchOrch->m_sensorsPollerEnabled);

        consumer->addToSync(entries);
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(gSwitchOrch->m_sensorsPollerEnabled);

        entries.clear();

        // Invalid value
        entries.push_back({"ASIC_SENSORS_POLLER_STATUS", "SET",
                           {{"admin_status", "bogus"}}});

        consumer->addToSync(entries);
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(gSwitchOrch->m_sensorsPollerEnabled);

        entries.clear();

        // Disable
        entries.push_back({"ASIC_SENSORS_POLLER_STATUS", "SET",
                           {{"admin_status", "disable"}}});

        consumer->addToSync(entries);
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_FALSE(gSwitchOrch->m_sensorsPollerEnabled);

        _unhook_sai_apis();
    }

    /*
     * Stub for SAI_SWITCH_ATTR_EXT_CBF_MODE_SUPPORTED: the single read
     * SwitchOrch::queryCbfModeCapability() makes to learn which class-based
     * forwarding realizations the adapter offers (bit (1 << mode) per
     * sai_next_hop_group_cbf_mode_t). Every other switch attribute is forwarded
     * to the real (vs) API so the rest of the constructor is unaffected.
     */
    namespace cbf_mode_attr_stub
    {
        static sai_status_t g_status = SAI_STATUS_NOT_SUPPORTED;
        static uint32_t g_mask = 0;
        static sai_switch_api_t g_patched;
        static sai_switch_api_t *g_orig = nullptr;

        static sai_status_t get_switch_attribute(sai_object_id_t switch_id,
                                                 uint32_t attr_count,
                                                 sai_attribute_t *attr_list)
        {
            for (uint32_t i = 0; i < attr_count; i++)
            {
                if (attr_list[i].id == static_cast<sai_attr_id_t>(SAI_SWITCH_ATTR_EXT_CBF_MODE_SUPPORTED))
                {
                    attr_list[i].value.u32 = g_mask;
                    return g_status;
                }
            }
            return g_orig->get_switch_attribute(switch_id, attr_count, attr_list);
        }

        static void install(sai_status_t status, uint32_t mask)
        {
            g_status = status;
            g_mask = mask;
            if (g_orig == nullptr)
            {
                g_orig = sai_switch_api;
                g_patched = *sai_switch_api;
                g_patched.get_switch_attribute = get_switch_attribute;
                sai_switch_api = &g_patched;
            }
        }

        static void remove()
        {
            if (g_orig != nullptr)
            {
                sai_switch_api = g_orig;
                g_orig = nullptr;
            }
        }
    }

    /*
     * SwitchOrch::queryCbfModeCapability() -- the one-read probe. The adapter
     * reports a bit mask of supported sai_next_hop_group_cbf_mode_t values in
     * SAI_SWITCH_ATTR_EXT_CBF_MODE_SUPPORTED; orchagent picks the realization
     * (one realization: hierarchical when offered, else flat-TP) and publishes it to STATE_DB
     * SWITCH_CAPABILITY|switch:ECMP_CBF_MODE (plus the legacy
     * ECMP_FLAT_TP_CAPABLE boolean). No enum-values iteration on this path.
     */
    class SwitchOrchCbfModeCapabilityTest : public SwitchOrchTest
    {
    protected:
        void SetUp() override
        {
            SwitchOrchTest::SetUp();
            /*
             * These tests assert the real capability read, so make the
             * precondition explicit rather than silently passing for the
             * wrong reason if a DUT-style override is lying around.
             */
            ASSERT_NE(access("/etc/swss/force_flat_tp", F_OK), 0)
                << "/etc/swss/force_flat_tp exists; a forced flat-TP override "
                   "would bypass the capability read under test";
            unsetenv("CBF_MODE_FORCE");
        }
        void TearDown() override
        {
            unsetenv("CBF_MODE_FORCE");
            cbf_mode_attr_stub::remove();
            SwitchOrchTest::TearDown();
        }
        string published(const string &field)
        {
            Table t(m_state_db.get(), "SWITCH_CAPABILITY");
            string value;
            return t.hget("switch", field, value) ? value : "<absent>";
        }
        static constexpr uint32_t HIER = 1u << SAI_NEXT_HOP_GROUP_CBF_MODE_HIERARCHICAL;
        static constexpr uint32_t FLAT = 1u << SAI_NEXT_HOP_GROUP_CBF_MODE_FLAT_TP;
    };

    /* Both realizations offered: hierarchical (ECMP CBF) wins over flat-TP. */
    TEST_F(SwitchOrchCbfModeCapabilityTest, HierarchicalPreferredWhenBothSupported)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_SUCCESS, HIER | FLAT);
        initSwitchOrch();
        EXPECT_TRUE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_FALSE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "hierarchical");
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_FLAT_TP_CAPABLE), "false");
    }

    TEST_F(SwitchOrchCbfModeCapabilityTest, HierarchicalWhenOnlyHierarchicalSupported)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_SUCCESS, HIER);
        initSwitchOrch();
        EXPECT_TRUE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_FALSE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "hierarchical");
    }

    TEST_F(SwitchOrchCbfModeCapabilityTest, FlatTpWhenOnlyFlatTpSupported)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_SUCCESS, FLAT);
        initSwitchOrch();
        EXPECT_FALSE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_TRUE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "flat_tp");
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_FLAT_TP_CAPABLE), "true");
    }

    /* Mask zero: the adapter answers but offers no class-based realization. */
    TEST_F(SwitchOrchCbfModeCapabilityTest, NoneWhenMaskIsZero)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_SUCCESS, 0);
        initSwitchOrch();
        EXPECT_FALSE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_FALSE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "none");
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_FLAT_TP_CAPABLE), "false");
    }

    /* Adapter without the attribute: no class-based forwarding at all. */
    TEST_F(SwitchOrchCbfModeCapabilityTest, NoneWhenAttributeUnsupported)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_NOT_SUPPORTED, HIER | FLAT);
        initSwitchOrch();
        EXPECT_FALSE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_FALSE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "none");
    }

    /* Lab override wins over the adapter's answer (used by the DVS suite). */
    TEST_F(SwitchOrchCbfModeCapabilityTest, ForceKnobOverridesAdapter)
    {
        cbf_mode_attr_stub::install(SAI_STATUS_SUCCESS, HIER | FLAT);
        setenv("CBF_MODE_FORCE", "flat_tp", 1);
        initSwitchOrch();
        EXPECT_TRUE(gSwitchOrch->checkFlatTpEcmpEnable());
        EXPECT_FALSE(gSwitchOrch->checkHierCbfEnable());
        EXPECT_EQ(published(SWITCH_CAPABILITY_TABLE_ECMP_CBF_MODE), "flat_tp");
    }

    // Fake gearbox PHY switches: phy0 and phy3 report two sensors, phy1 reports none.
    const sai_object_id_t _ut_phy0_oid = 0x2114d71000000000;
    const sai_object_id_t _ut_phy1_oid = 0x2114d71000000001;
    const sai_object_id_t _ut_phy3_oid = 0x2114d71000000003;
    int _ut_phy_temp_list_calls;
    // Flex counter keys registered on the PHYs, and PHY_TEMPERATURE group settings
    vector<string> _ut_phy_flex_counter_keys;
    vector<string> _ut_phy_group_operations;
    vector<string> _ut_phy_group_poll_intervals;

    bool _ut_is_phy(sai_object_id_t oid)
    {
        return oid == _ut_phy0_oid || oid == _ut_phy1_oid || oid == _ut_phy3_oid;
    }

    string _ut_s8_string(const sai_s8_list_t &list)
    {
        return list.list ? string(reinterpret_cast<const char *>(list.list), list.count) : string();
    }

    sai_status_t _ut_stub_phy_get_switch_attribute(
        _In_ sai_object_id_t switch_id,
        _In_ uint32_t attr_count,
        _Inout_ sai_attribute_t *attr_list)
    {
        if (switch_id == _ut_phy1_oid)
        {
            return SAI_STATUS_NOT_SUPPORTED;
        }
        if (!_ut_is_phy(switch_id))
        {
            return pold_sai_switch_api->get_switch_attribute(switch_id, attr_count, attr_list);
        }
        if (attr_list[0].id == SAI_SWITCH_ATTR_MAX_NUMBER_OF_TEMP_SENSORS)
        {
            attr_list[0].value.u8 = 2;
            return SAI_STATUS_SUCCESS;
        }
        _ut_phy_temp_list_calls++;
        return SAI_STATUS_FAILURE;
    }

    sai_status_t _ut_stub_phy_set_switch_attribute(
        _In_ sai_object_id_t switch_id,
        _In_ const sai_attribute_t *attr)
    {
        if (!_ut_is_phy(switch_id))
        {
            return pold_sai_switch_api->set_switch_attribute(switch_id, attr);
        }
        if (attr->id == SAI_REDIS_SWITCH_ATTR_FLEX_COUNTER)
        {
            auto param = static_cast<const sai_redis_flex_counter_parameter_t *>(attr->value.ptr);
            _ut_phy_flex_counter_keys.push_back(_ut_s8_string(param->counter_key) + "=" +
                                                _ut_s8_string(param->counter_field_name) + ":" +
                                                _ut_s8_string(param->counter_ids));
        }
        else if (attr->id == SAI_REDIS_SWITCH_ATTR_FLEX_COUNTER_GROUP)
        {
            auto param = static_cast<const sai_redis_flex_counter_group_parameter_t *>(attr->value.ptr);
            if (_ut_s8_string(param->counter_group_name) == PHY_TEMPERATURE_FLEX_COUNTER_GROUP)
            {
                if (!_ut_s8_string(param->operation).empty())
                {
                    _ut_phy_group_operations.push_back(_ut_s8_string(param->operation));
                }
                if (!_ut_s8_string(param->poll_interval).empty())
                {
                    _ut_phy_group_poll_intervals.push_back(_ut_s8_string(param->poll_interval));
                }
            }
        }
        return SAI_STATUS_SUCCESS;
    }

    class SwitchOrchPhySensorsTest : public SwitchOrchTest
    {
    protected:
        void SetUp() override
        {
            SwitchOrchTest::SetUp();

            ut_sai_switch_api = *sai_switch_api;
            pold_sai_switch_api = sai_switch_api;
            ut_sai_switch_api.get_switch_attribute = _ut_stub_phy_get_switch_attribute;
            ut_sai_switch_api.set_switch_attribute = _ut_stub_phy_set_switch_attribute;
            sai_switch_api = &ut_sai_switch_api;
            _ut_phy_temp_list_calls = 0;
            _ut_phy_flex_counter_keys.clear();
            _ut_phy_group_operations.clear();
            _ut_phy_group_poll_intervals.clear();
            // Group settings go to every gearbox switch; one is enough to observe them.
            m_savedGearboxOids = gGearboxOids;
            gGearboxOids = {_ut_phy0_oid};
        }

        void TearDown() override
        {
            gGearboxOids = m_savedGearboxOids;
            _unhook_sai_apis();
            SwitchOrchTest::TearDown();
        }

        void initWithGearbox()
        {
            Table gearboxTable(m_app_db.get(), "_GEARBOX_TABLE");
            gearboxTable.set("phy:0", { {"phy_id", "0"}, {"phy_oid", sai_serialize_object_id(_ut_phy0_oid)} });
            gearboxTable.set("phy:1", { {"phy_id", "1"}, {"phy_oid", sai_serialize_object_id(_ut_phy1_oid)} });
            // phy2 failed create_switch, so orchagent never published its oid.
            gearboxTable.set("phy:2", { {"phy_id", "2"} });
            gearboxTable.set("phy:3", { {"phy_id", "3"}, {"phy_oid", sai_serialize_object_id(_ut_phy3_oid)} });
            gearboxTable.set("GearboxConfigDone", { {"success", ""} });
            initSwitchOrch();
        }

        vector<string> phyKeys()
        {
            vector<string> keys;
            Table(m_state_db.get(), STATE_PHY_TEMPERATURE_INFO_TABLE_NAME).getKeys(keys);
            sort(keys.begin(), keys.end());
            return keys;
        }

        vector<sai_object_id_t> m_savedGearboxOids;
    };

    TEST_F(SwitchOrchPhySensorsTest, RegistersPhysWithGbsyncd)
    {
        initWithGearbox();

        // phy2 has no oid, so it is the only PHY left out.
        EXPECT_EQ(_ut_phy_flex_counter_keys, vector<string>({
            "PHY_TEMPERATURE:oid:0x2114d71000000000=SWITCH_ATTR_ID_LIST:SAI_SWITCH_ATTR_TEMP_LIST",
            "PHY_TEMPERATURE:oid:0x2114d71000000001=SWITCH_ATTR_ID_LIST:SAI_SWITCH_ATTR_TEMP_LIST",
            "PHY_TEMPERATURE:oid:0x2114d71000000003=SWITCH_ATTR_ID_LIST:SAI_SWITCH_ATTR_TEMP_LIST"}));
        EXPECT_EQ(_ut_phy_group_poll_intervals, vector<string>({DEFAULT_PHY_SENSORS_POLLER_INTERVAL}));
        EXPECT_EQ(_ut_phy_temp_list_calls, 0);
    }

    TEST_F(SwitchOrchPhySensorsTest, ClearDropsEntries)
    {
        initWithGearbox();
        Table(m_state_db.get(), STATE_PHY_TEMPERATURE_INFO_TABLE_NAME).set("phy0", { {"temperature_0", "45"} });
        gSwitchOrch->clearPhySensorsTable();
        EXPECT_TRUE(phyKeys().empty());
    }

    TEST_F(SwitchOrchPhySensorsTest, InitDropsStaleEntries)
    {
        Table(m_state_db.get(), STATE_PHY_TEMPERATURE_INFO_TABLE_NAME).set("phy2", { {"temperature_0", "60"} });
        initWithGearbox();
        EXPECT_TRUE(phyKeys().empty());
    }

    TEST_F(SwitchOrchPhySensorsTest, NoGearboxPollsNothing)
    {
        Table(m_state_db.get(), STATE_PHY_TEMPERATURE_INFO_TABLE_NAME).set("phy0", { {"temperature_0", "60"} });
        initSwitchOrch();
        EXPECT_TRUE(phyKeys().empty());
        EXPECT_TRUE(_ut_phy_flex_counter_keys.empty());
    }

    /*
     * SWITCH_HASH on the V4/V6-only (broadcom) path: the orch owns one hash
     * object per address family and the cache must follow what reached SAI.
     *
     * DVS cannot reach this code: vslib answers SAI_SWITCH_ATTR_ECMP_HASH, so
     * platformSupportsOnlyV4V6 is false and DEL takes the historical refusal
     * branch.  These tests stub the switch and hash APIs to look like DNX/XGS:
     * the generic attribute fails, the per-family attributes read NULL at boot,
     * and hash objects are created and rewritten through sai_hash_api.
     */
    namespace hash_stub
    {
        sai_hash_api_t ut_sai_hash_api;
        sai_hash_api_t *pold_sai_hash_api;
        sai_switch_api_t ut_sai_switch_hash_api;
        sai_switch_api_t *pold_sai_switch_hash_api;

        sai_object_id_t next_oid;
        map<sai_attr_id_t, sai_object_id_t> bound;                  // switch attr -> hash object
        map<sai_object_id_t, set<sai_native_hash_field_t>> fields; // hash object -> field list
        set<sai_native_hash_field_t> reject_fields;                // list the "V6 side" refuses
        sai_object_id_t reject_oid;                                // object that refuses it
        uint32_t set_hash_attribute_calls;
        uint32_t create_hash_calls;
        map<sai_attr_id_t, uint32_t> scalar;                       // last seed/offset written

        void reset()
        {
            next_oid = 0x1000;
            bound.clear();
            fields.clear();
            reject_fields.clear();
            reject_oid = SAI_NULL_OBJECT_ID;
            set_hash_attribute_calls = 0;
            create_hash_calls = 0;
            scalar.clear();
        }

        bool is_family_attr(sai_attr_id_t id)
        {
            return id == SAI_SWITCH_ATTR_ECMP_HASH_IPV4 || id == SAI_SWITCH_ATTR_ECMP_HASH_IPV6 ||
                   id == SAI_SWITCH_ATTR_LAG_HASH_IPV4 || id == SAI_SWITCH_ATTR_LAG_HASH_IPV6;
        }

        set<sai_native_hash_field_t> to_set(const sai_s32_list_t &list)
        {
            set<sai_native_hash_field_t> out;
            for (uint32_t i = 0; i < list.count; i++)
            {
                out.insert(static_cast<sai_native_hash_field_t>(list.list[i]));
            }
            return out;
        }

        sai_status_t create_hash(sai_object_id_t *oid, sai_object_id_t, uint32_t attr_count, const sai_attribute_t *attr_list)
        {
            create_hash_calls++;
            *oid = next_oid++;
            for (uint32_t i = 0; i < attr_count; i++)
            {
                if (attr_list[i].id == SAI_HASH_ATTR_NATIVE_HASH_FIELD_LIST)
                {
                    fields[*oid] = to_set(attr_list[i].value.s32list);
                }
            }
            return SAI_STATUS_SUCCESS;
        }

        sai_status_t set_hash_attribute(sai_object_id_t oid, const sai_attribute_t *attr)
        {
            set_hash_attribute_calls++;
            if (attr->id != SAI_HASH_ATTR_NATIVE_HASH_FIELD_LIST)
            {
                return SAI_STATUS_SUCCESS;
            }
            auto hfSet = to_set(attr->value.s32list);
            if (oid == reject_oid && hfSet == reject_fields)
            {
                return SAI_STATUS_INVALID_PARAMETER;
            }
            fields[oid] = hfSet;
            return SAI_STATUS_SUCCESS;
        }

        sai_status_t set_switch_attribute(sai_object_id_t switch_id, const sai_attribute_t *attr)
        {
            if (is_family_attr(attr->id))
            {
                bound[attr->id] = attr->value.oid;
                return SAI_STATUS_SUCCESS;
            }
            if (attr->id == SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED || attr->id == SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED)
            {
                scalar[attr->id] = attr->value.u32;
                return SAI_STATUS_SUCCESS;
            }
            if (attr->id == SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_OFFSET || attr->id == SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET)
            {
                scalar[attr->id] = attr->value.u8;
                return SAI_STATUS_SUCCESS;
            }
            return pold_sai_switch_hash_api->set_switch_attribute(switch_id, attr);
        }

        sai_status_t get_switch_attribute(sai_object_id_t switch_id, uint32_t attr_count, sai_attribute_t *attr_list)
        {
            if (attr_count == 1)
            {
                if (attr_list[0].id == SAI_SWITCH_ATTR_ECMP_HASH || attr_list[0].id == SAI_SWITCH_ATTR_LAG_HASH)
                {
                    return SAI_STATUS_NOT_SUPPORTED;
                }
                if (is_family_attr(attr_list[0].id))
                {
                    auto it = bound.find(attr_list[0].id);
                    attr_list[0].value.oid = (it == bound.end()) ? SAI_NULL_OBJECT_ID : it->second;
                    return SAI_STATUS_SUCCESS;
                }
            }
            return pold_sai_switch_hash_api->get_switch_attribute(switch_id, attr_count, attr_list);
        }

        void hook()
        {
            reset();
            pold_sai_switch_hash_api = sai_switch_api;
            ut_sai_switch_hash_api = *sai_switch_api;
            ut_sai_switch_hash_api.set_switch_attribute = set_switch_attribute;
            ut_sai_switch_hash_api.get_switch_attribute = get_switch_attribute;
            sai_switch_api = &ut_sai_switch_hash_api;

            pold_sai_hash_api = sai_hash_api;
            ut_sai_hash_api = *sai_hash_api;
            ut_sai_hash_api.create_hash = create_hash;
            ut_sai_hash_api.set_hash_attribute = set_hash_attribute;
            sai_hash_api = &ut_sai_hash_api;
        }

        void unhook()
        {
            sai_switch_api = pold_sai_switch_hash_api;
            sai_hash_api = pold_sai_hash_api;
        }
    }

    class SwitchOrchHashTest : public SwitchOrchTest
    {
    protected:
        const set<sai_native_hash_field_t> default4Tuple = {
            SAI_NATIVE_HASH_FIELD_SRC_IP,
            SAI_NATIVE_HASH_FIELD_DST_IP,
            SAI_NATIVE_HASH_FIELD_L4_SRC_PORT,
            SAI_NATIVE_HASH_FIELD_L4_DST_PORT
        };
        // The NOS-10118 poison list: accepted on V4, rejected on V6 by the platform.
        const set<sai_native_hash_field_t> l2Only = {
            SAI_NATIVE_HASH_FIELD_DST_MAC,
            SAI_NATIVE_HASH_FIELD_SRC_MAC,
            SAI_NATIVE_HASH_FIELD_ETHERTYPE,
            SAI_NATIVE_HASH_FIELD_VLAN_ID,
            SAI_NATIVE_HASH_FIELD_IPV6_FLOW_LABEL
        };

        void SetUp() override
        {
            SwitchOrchTest::SetUp();
            hash_stub::hook();
            initSwitchOrch();

            // The constructor probed the stubbed switch: generic attribute
            // unsupported, per-family attributes NULL -> broadcom-style platform.
            ASSERT_TRUE(gSwitchOrch->m_switchHashDefaults.ecmpHash.platformSupportsOnlyV4V6);
            ASSERT_TRUE(gSwitchOrch->m_switchHashDefaults.lagHash.platformSupportsOnlyV4V6);
            ASSERT_EQ(gSwitchOrch->m_switchHashDefaults.lagHash.v4Oid, SAI_NULL_OBJECT_ID);
            ASSERT_EQ(gSwitchOrch->m_switchHashDefaults.lagHash.v6Oid, SAI_NULL_OBJECT_ID);

            // Capabilities come from the real vslib probe; pin the ones the SET
            // path gates on so the test does not depend on what vslib reports.
            auto &cap = gSwitchOrch->swCap;
            cap.hashCapabilities.nativeHashFieldList.isAttrSupported = true;
            cap.hashCapabilities.nativeHashFieldList.isEnumSupported = true;
            cap.hashCapabilities.nativeHashFieldList.hfSet.insert(default4Tuple.begin(), default4Tuple.end());
            cap.hashCapabilities.nativeHashFieldList.hfSet.insert(l2Only.begin(), l2Only.end());
            cap.switchCapabilities.ecmpHash.isAttrSupported = true;
            cap.switchCapabilities.lagHash.isAttrSupported = true;
        }

        void TearDown() override
        {
            hash_stub::unhook();
            SwitchOrchTest::TearDown();
        }

        SwitchHash lagHash(const set<sai_native_hash_field_t> &value)
        {
            SwitchHash h;
            h.lag_hash.value = value;
            h.lag_hash.is_set = true;
            return h;
        }

        sai_object_id_t lagV4() { return gSwitchOrch->m_switchHashDefaults.lagHash.v4Oid; }
        sai_object_id_t lagV6() { return gSwitchOrch->m_switchHashDefaults.lagHash.v6Oid; }
        const SwitchHash &cache() { return gSwitchOrch->swHlpr.getSwHash(); }
    };

    /* First SET creates and binds one object per family, and the cache records it. */
    TEST_F(SwitchOrchHashTest, SetCreatesBindsAndCaches)
    {
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(default4Tuple)));

        ASSERT_EQ(hash_stub::create_hash_calls, 2u);
        ASSERT_NE(lagV4(), SAI_NULL_OBJECT_ID);
        ASSERT_NE(lagV6(), SAI_NULL_OBJECT_ID);
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV4], lagV4());
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV6], lagV6());
        ASSERT_EQ(hash_stub::fields[lagV4()], default4Tuple);
        ASSERT_EQ(hash_stub::fields[lagV6()], default4Tuple);

        ASSERT_TRUE(cache().lag_hash.is_set);
        ASSERT_EQ(cache().lag_hash.value, default4Tuple);
        ASSERT_TRUE(gSwitchOrch->m_switchHashDefaults.lagHash.fieldListTouched);
        ASSERT_FALSE(gSwitchOrch->m_switchHashDefaults.ecmpHash.fieldListTouched);
    }

    /*
     * NOS-10118 defect 3 + the review's finding 1: on the reuse path V4 is
     * written before V6.  When the platform rejects the new list on V6, the
     * cache must not keep the old list - otherwise a SET of that old list
     * diffs as a no-op and V4 stays on the rejected list forever.
     */
    TEST_F(SwitchOrchHashTest, PartialFieldListFailureInvalidatesCacheAndNextSetReprograms)
    {
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(default4Tuple)));
        auto v4 = lagV4();
        auto v6 = lagV6();

        hash_stub::reject_oid = v6;
        hash_stub::reject_fields = l2Only;

        ASSERT_FALSE(gSwitchOrch->setSwitchHash(lagHash(l2Only)));

        // Hardware is split: V4 took the list, V6 refused it.
        ASSERT_EQ(hash_stub::fields[v4], l2Only);
        ASSERT_EQ(hash_stub::fields[v6], default4Tuple);
        // The cache says "unknown", not "still the 4-tuple".
        ASSERT_FALSE(cache().lag_hash.is_set);
        ASSERT_TRUE(cache().lag_hash.value.empty());
        // Objects survive; nothing was re-created.
        ASSERT_EQ(lagV4(), v4);
        ASSERT_EQ(lagV6(), v6);
        ASSERT_EQ(hash_stub::create_hash_calls, 2u);

        // The restore the CLI issues: SET the value CONFIG_DB already held.
        auto calls = hash_stub::set_hash_attribute_calls;
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(default4Tuple)));
        ASSERT_GT(hash_stub::set_hash_attribute_calls, calls);
        ASSERT_EQ(hash_stub::fields[v4], default4Tuple);
        ASSERT_EQ(hash_stub::fields[v6], default4Tuple);
        ASSERT_TRUE(cache().lag_hash.is_set);
        ASSERT_EQ(cache().lag_hash.value, default4Tuple);
        ASSERT_EQ(hash_stub::create_hash_calls, 2u);
    }

    /*
     * A failed apply can leave a switch attribute unbound while the hash object
     * survives.  The reuse path must notice and re-bind rather than leave the
     * family degenerate, and must not allocate a second pair to do so.
     */
    TEST_F(SwitchOrchHashTest, ReusePathRebindsDroppedBinding)
    {
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(default4Tuple)));
        auto v4 = lagV4();
        auto v6 = lagV6();

        // Drop the V6 binding behind the orch's back, then SET a new list.
        hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV6] = SAI_NULL_OBJECT_ID;
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(l2Only)));
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV6], v6);
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV4], v4);
        ASSERT_EQ(hash_stub::create_hash_calls, 2u);
    }

    /* DEL after a SET: default 4-tuple on both objects, cache empty, ECMP untouched. */
    TEST_F(SwitchOrchHashTest, ResetProgramsDefaultAndLeavesOtherFamilyAlone)
    {
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(l2Only)));
        auto v4 = lagV4();
        auto v6 = lagV6();
        ASSERT_EQ(hash_stub::fields[v4], l2Only);

        ASSERT_TRUE(gSwitchOrch->resetSwitchHash());

        ASSERT_EQ(hash_stub::fields[v4], default4Tuple);
        ASSERT_EQ(hash_stub::fields[v6], default4Tuple);
        // Never unbound: SAI_NULL_OBJECT_ID is not a reset on this platform.
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV4], v4);
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV6], v6);
        // Objects retained for the next SET.
        ASSERT_EQ(lagV4(), v4);
        ASSERT_EQ(lagV6(), v6);
        ASSERT_EQ(hash_stub::create_hash_calls, 2u);
        // ECMP was never configured: no object, no binding, no write.
        ASSERT_EQ(gSwitchOrch->m_switchHashDefaults.ecmpHash.v4Oid, SAI_NULL_OBJECT_ID);
        ASSERT_EQ(hash_stub::bound.count(SAI_SWITCH_ATTR_ECMP_HASH_IPV4), 0u);
        ASSERT_FALSE(gSwitchOrch->m_switchHashDefaults.ecmpHash.fieldListTouched);

        ASSERT_FALSE(cache().lag_hash.is_set);
        ASSERT_TRUE(cache().lag_hash.value.empty());

        // Re-provision reuses the same pair.
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(l2Only)));
        ASSERT_EQ(lagV4(), v4);
        ASSERT_EQ(lagV6(), v6);
        ASSERT_EQ(hash_stub::create_hash_calls, 2u);
    }

    /*
     * NOS-10118 as MINT hits it: partial SET (cache unset, V4 holds the poison
     * list) followed by the GCU rollback's DEL.  The reset must not trust the
     * cache and must still restore the default on the family that was touched.
     */
    TEST_F(SwitchOrchHashTest, ResetAfterPartialSetRestoresDefault)
    {
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(lagHash(default4Tuple)));
        auto v4 = lagV4();
        auto v6 = lagV6();
        hash_stub::reject_oid = v6;
        hash_stub::reject_fields = l2Only;
        ASSERT_FALSE(gSwitchOrch->setSwitchHash(lagHash(l2Only)));
        ASSERT_EQ(hash_stub::fields[v4], l2Only);
        ASSERT_FALSE(cache().lag_hash.is_set);

        ASSERT_TRUE(gSwitchOrch->resetSwitchHash());

        ASSERT_EQ(hash_stub::fields[v4], default4Tuple);
        ASSERT_EQ(hash_stub::fields[v6], default4Tuple);
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV4], v4);
        ASSERT_EQ(hash_stub::bound[SAI_SWITCH_ATTR_LAG_HASH_IPV6], v6);
        ASSERT_FALSE(cache().lag_hash.is_set);
    }

    /* DEL with nothing ever programmed touches no hash object. */
    TEST_F(SwitchOrchHashTest, ResetWithNothingProgrammedIsNoop)
    {
        ASSERT_TRUE(gSwitchOrch->resetSwitchHash());

        ASSERT_EQ(hash_stub::create_hash_calls, 0u);
        ASSERT_EQ(hash_stub::set_hash_attribute_calls, 0u);
        ASSERT_TRUE(hash_stub::bound.empty());
        ASSERT_FALSE(cache().lag_hash.is_set);
        ASSERT_FALSE(cache().ecmp_hash.is_set);
    }

    /*
     * DEL of a CONFIG_DB seed puts back the MAC-derived seed, not 0. Nothing
     * else would restore it: the APPL_DB replay stays skipped because the MAC
     * derivation still owns the attribute.
     */
    TEST_F(SwitchOrchHashTest, ResetRestoresMacDerivedSeed)
    {
        auto savedMac = gMacAddress;
        gMacAddress = MacAddress("00:11:22:33:44:55");
        gSwitchOrch->swCap.switchCapabilities.lagHashSeed.isAttrSupported = true;

        gSwitchOrch->initHashSeedFromMac(false);
        ASSERT_TRUE(gSwitchOrch->m_lagHashSeedFromMac);
        auto macSeed = hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED];

        SwitchHash h;
        h.lag_hash_seed.value = macSeed ^ 0x1234;
        h.lag_hash_seed.is_set = true;
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(h));
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], macSeed ^ 0x1234);

        ASSERT_TRUE(gSwitchOrch->resetSwitchHash());
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], macSeed);
        ASSERT_FALSE(cache().lag_hash_seed.is_set);

        gMacAddress = savedMac;
    }

    /*
     * Without a MAC-derived seed, DEL falls back to the APPL_DB SWITCH_TABLE
     * template (switch.json.j2) for seed and offset, and to the SAI default
     * when the template has no value either.
     */
    TEST_F(SwitchOrchHashTest, ResetRestoresAppDbTemplateSeedAndOffset)
    {
        auto &cap = gSwitchOrch->swCap.switchCapabilities;
        cap.lagHashSeed.isAttrSupported = true;
        cap.lagHashOffset.isAttrSupported = true;
        cap.ecmpHashSeed.isAttrSupported = true;
        // No MAC-derived seed. Set it explicitly: the constructor derives one
        // whenever an earlier test has left gMacAddress set.
        gSwitchOrch->m_lagHashSeedFromMac = false;
        gSwitchOrch->m_ecmpHashSeedFromMac = false;

        Table appSwitchTable(m_app_db.get(), APP_SWITCH_TABLE_NAME);
        appSwitchTable.set("switch", { { "lag_hash_seed", "10" }, { "lag_hash_offset", "10" } });

        SwitchHash h;
        h.lag_hash_seed.value = 77;
        h.lag_hash_seed.is_set = true;
        h.lag_hash_offset.value = 5;
        h.lag_hash_offset.is_set = true;
        h.ecmp_hash_seed.value = 99;
        h.ecmp_hash_seed.is_set = true;
        ASSERT_TRUE(gSwitchOrch->setSwitchHash(h));
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], 77u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET], 5u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED], 99u);

        ASSERT_TRUE(gSwitchOrch->resetSwitchHash());
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], 10u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET], 10u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED], 0u);
        ASSERT_FALSE(cache().lag_hash_seed.is_set);
        ASSERT_FALSE(cache().lag_hash_offset.is_set);
        ASSERT_FALSE(cache().ecmp_hash_seed.is_set);

        appSwitchTable.del("switch");
    }

    /*
     * Models the swssconfig switch.json replay that follows orchagent start:
     * the templated seed/offset (0, or 10 on LeafRouter) must not overwrite what
     * SWITCH_HASH|GLOBAL already programmed.
     */
    class SwitchOrchHashTemplateTest : public SwitchOrchHashTest
    {
    protected:
        void SetUp() override
        {
            SwitchOrchHashTest::SetUp();
            auto &cap = gSwitchOrch->swCap.switchCapabilities;
            cap.ecmpHashSeed.isAttrSupported = true;
            cap.lagHashSeed.isAttrSupported = true;
            cap.ecmpHashOffset.isAttrSupported = true;
            cap.lagHashOffset.isAttrSupported = true;
            // No MAC-derived seed, so CONFIG_DB is the only possible owner.
            gSwitchOrch->m_ecmpHashSeedFromMac = false;
            gSwitchOrch->m_lagHashSeedFromMac = false;
        }

        void push(const string &table, const string &key, const vector<FieldValueTuple> &fvs)
        {
            // The offset arms query SAI capability; pin it to supported so a
            // skip can only come from the ownership guard.
            hftelorch_sai_wrap_ut::HFTelSaiHookGuard guard(hftelorch_sai_wrap_ut::setSaiHookAllSupported);
            auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(table));
            ASSERT_NE(consumer, nullptr);
            consumer->addToSync({ { key, SET_COMMAND, fvs } });
            static_cast<Orch *>(gSwitchOrch)->doTask();
            ASSERT_TRUE(consumer->m_toSync.empty());
        }

        void configureHash(const vector<FieldValueTuple> &fvs) { push(CFG_SWITCH_HASH_TABLE_NAME, "GLOBAL", fvs); }
        void replayTemplate(const vector<FieldValueTuple> &fvs) { push(APP_SWITCH_TABLE_NAME, "switch", fvs); }
    };

    TEST_F(SwitchOrchHashTemplateTest, TemplateReplaySkipsConfigOwnedOffset)
    {
        configureHash({ { "ecmp_hash_offset", "7" }, { "lag_hash_offset", "3" } });
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_OFFSET], 7u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET], 3u);

        replayTemplate({ { "ecmp_hash_offset", "10" }, { "lag_hash_offset", "10" } });

        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_OFFSET], 7u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET], 3u);
        ASSERT_EQ(cache().ecmp_hash_offset.value, 7u);
        ASSERT_EQ(cache().lag_hash_offset.value, 3u);
    }

    TEST_F(SwitchOrchHashTemplateTest, TemplateReplaySkipsConfigOwnedSeed)
    {
        configureHash({ { "ecmp_hash_seed", "77" }, { "lag_hash_seed", "88" } });
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED], 77u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], 88u);

        replayTemplate({ { "ecmp_hash_seed", "10" }, { "lag_hash_seed", "10" } });

        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED], 77u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], 88u);
    }

    /* Control for the two tests above: an unowned attribute takes the template value. */
    TEST_F(SwitchOrchHashTemplateTest, TemplateReplayProgramsUnownedSeedAndOffset)
    {
        replayTemplate({ { "ecmp_hash_seed", "10" }, { "lag_hash_seed", "10" },
                         { "ecmp_hash_offset", "10" }, { "lag_hash_offset", "10" } });

        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_SEED], 10u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_SEED], 10u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_ECMP_DEFAULT_HASH_OFFSET], 10u);
        ASSERT_EQ(hash_stub::scalar[SAI_SWITCH_ATTR_LAG_DEFAULT_HASH_OFFSET], 10u);
    }

>>>>>>> 0fd97eec (NOS-25629: [switchorch] Treat a repeated ASIC sensors poller enable as a no-op (#2184))
    // A SWITCH_TABLE DEL returns the VxLAN switch attributes the table set to
    // their defaults: the SAI default UDP port, the router MAC the SAI reported
    // before it was first changed, and the default UDP source port mode (by
    // removing the switch tunnel object).
    TEST_F(SwitchOrchTest, SwitchTableDelRestoresVxlanDefaults)
    {
        _hook_sai_apis();
        initSwitchOrch();

        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(APP_SWITCH_TABLE_NAME));
        consumer->addToSync({{"switch", SET_COMMAND,
                              {
                                  {"vxlan_port", "13330"},
                                  {"vxlan_router_mac", "00:12:34:56:78:9a"},
                                  {"vxlan_sport", "1024"}
                              }}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(consumer->m_toSync.empty());
        ASSERT_TRUE(_ut_create_switch_tunnel_called);
        ASSERT_EQ(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT].value.u16, 13330);
        ASSERT_EQ(swss::MacAddress(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC].value.mac),
                  swss::MacAddress("00:12:34:56:78:9a"));

        // A second SET must not overwrite the saved defaults with configured values.
        consumer->addToSync({{"switch", SET_COMMAND,
                              {
                                  {"vxlan_port", "4790"},
                                  {"vxlan_router_mac", "00:12:34:56:78:9b"}
                              }}});
        static_cast<Orch *>(gSwitchOrch)->doTask();

        _ut_vxlan_switch_attrs_set.clear();
        consumer->addToSync({{"switch", DEL_COMMAND, {}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();

        ASSERT_TRUE(consumer->m_toSync.empty());
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT), 1U);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT].value.u16, VXLAN_DEFAULT_UDP_PORT);
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC), 1U);
        EXPECT_EQ(swss::MacAddress(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC].value.mac),
                  _ut_vxlan_router_mac_default);
        EXPECT_EQ(_ut_removed_switch_tunnel, 0x5678U);

        // Nothing is left to restore: another DEL makes no SAI calls.
        _ut_vxlan_switch_attrs_set.clear();
        _ut_removed_switch_tunnel = SAI_NULL_OBJECT_ID;
        consumer->addToSync({{"switch", DEL_COMMAND, {}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        EXPECT_TRUE(consumer->m_toSync.empty());
        EXPECT_TRUE(_ut_vxlan_switch_attrs_set.empty());
        EXPECT_EQ(_ut_removed_switch_tunnel, SAI_NULL_OBJECT_ID);

        // After a DEL the switch tunnel is created again on the next vxlan_sport SET.
        _ut_create_switch_tunnel_called = false;
        consumer->addToSync({{"switch", SET_COMMAND, {{"vxlan_sport", "2048"}}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        EXPECT_TRUE(_ut_create_switch_tunnel_called);

        _unhook_sai_apis();
    }

    // A retryable failure restoring one attribute keeps the DEL queued. The retry
    // restores only what is still outstanding: attributes already restored, and
    // the switch tunnel already removed, are not written again.
    TEST_F(SwitchOrchTest, SwitchTableDelRetriesOnlyOutstandingRestores)
    {
        _hook_sai_apis();
        initSwitchOrch();

        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(APP_SWITCH_TABLE_NAME));
        consumer->addToSync({{"switch", SET_COMMAND,
                              {
                                  {"vxlan_port", "13330"},
                                  {"vxlan_router_mac", "00:12:34:56:78:9a"},
                                  {"vxlan_sport", "1024"}
                              }}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(consumer->m_toSync.empty());

        _ut_vxlan_switch_attrs_set.clear();
        _ut_vxlan_switch_attr_set_count.clear();
        _ut_vxlan_switch_attr_fail_once = SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC;
        consumer->addToSync({{"switch", DEL_COMMAND, {}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();

        EXPECT_EQ(consumer->m_toSync.size(), 1U);
        EXPECT_EQ(_ut_vxlan_switch_attr_set_count[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT], 1);
        EXPECT_EQ(_ut_vxlan_switch_attr_set_count[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC], 1);
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT), 1U);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT].value.u16, VXLAN_DEFAULT_UDP_PORT);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC), 0U);
        EXPECT_EQ(_ut_remove_switch_tunnel_count, 1);

        static_cast<Orch *>(gSwitchOrch)->doTask();

        EXPECT_TRUE(consumer->m_toSync.empty());
        EXPECT_EQ(_ut_vxlan_switch_attr_set_count[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT], 1);
        EXPECT_EQ(_ut_vxlan_switch_attr_set_count[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC], 2);
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC), 1U);
        EXPECT_EQ(swss::MacAddress(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC].value.mac),
                  _ut_vxlan_router_mac_default);
        EXPECT_EQ(_ut_remove_switch_tunnel_count, 1);

        _unhook_sai_apis();
    }

    // If the SAI cannot report the vendor default router MAC, a DEL restores
    // the router MAC to the switch MAC, along with the UDP port.
    TEST_F(SwitchOrchTest, SwitchTableDelRouterMacFallsBackToSwitchMac)
    {
        const swss::MacAddress savedSwitchMac = gMacAddress;
        const swss::MacAddress switchMac("00:11:22:33:44:55");
        gMacAddress = switchMac;
        _ut_vxlan_router_mac_get_fails = true;
        _hook_sai_apis();
        initSwitchOrch();

        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(APP_SWITCH_TABLE_NAME));
        consumer->addToSync({{"switch", SET_COMMAND,
                              {
                                  {"vxlan_port", "13330"},
                                  {"vxlan_router_mac", "00:12:34:56:78:9a"}
                              }}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(consumer->m_toSync.empty());

        _ut_vxlan_switch_attrs_set.clear();
        consumer->addToSync({{"switch", DEL_COMMAND, {}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();

        EXPECT_TRUE(consumer->m_toSync.empty());
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT), 1U);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT].value.u16, VXLAN_DEFAULT_UDP_PORT);
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC), 1U);
        EXPECT_EQ(swss::MacAddress(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC].value.mac),
                  switchMac);

        gMacAddress = savedSwitchMac;
        _unhook_sai_apis();
    }

    // If neither the SAI default nor the switch MAC is known, a DEL still
    // restores the UDP port and leaves the router MAC as configured.
    TEST_F(SwitchOrchTest, SwitchTableDelWithoutRouterMacDefault)
    {
        const swss::MacAddress savedSwitchMac = gMacAddress;
        gMacAddress = swss::MacAddress();
        _ut_vxlan_router_mac_get_fails = true;
        _hook_sai_apis();
        initSwitchOrch();

        auto consumer = dynamic_cast<Consumer *>(gSwitchOrch->getExecutor(APP_SWITCH_TABLE_NAME));
        consumer->addToSync({{"switch", SET_COMMAND,
                              {
                                  {"vxlan_port", "13330"},
                                  {"vxlan_router_mac", "00:12:34:56:78:9a"}
                              }}});
        static_cast<Orch *>(gSwitchOrch)->doTask();
        ASSERT_TRUE(consumer->m_toSync.empty());

        _ut_vxlan_switch_attrs_set.clear();
        consumer->addToSync({{"switch", DEL_COMMAND, {}}});
        static_cast<Orch *>(gSwitchOrch)->doTask();

        EXPECT_TRUE(consumer->m_toSync.empty());
        ASSERT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT), 1U);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set[SAI_SWITCH_ATTR_VXLAN_DEFAULT_PORT].value.u16, VXLAN_DEFAULT_UDP_PORT);
        EXPECT_EQ(_ut_vxlan_switch_attrs_set.count(SAI_SWITCH_ATTR_VXLAN_DEFAULT_ROUTER_MAC), 0U);
        EXPECT_EQ(_ut_removed_switch_tunnel, SAI_NULL_OBJECT_ID);

        gMacAddress = savedSwitchMac;
        _unhook_sai_apis();
    }
}
