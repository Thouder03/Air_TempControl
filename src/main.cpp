#define BLINKER_WIFI // 通讯方式
#include "Json.h"
#include <Blinker.h>
#include <DS18B20.h>
#include <WiFiManager.h>
#include <ESP8266WiFi.h>

// 本地IP地址：192.168.WIFI_IP_P3.WIFI_IP_P4
#define WIFI_IP_P3 31
#define WIFI_IP_P4 99
#define IRWIFI_IP_P4 100
char auth[] = "a7a54a69272c";                             // 这里填写设备密钥
char ssid[] = "HUAWEI-Vip";                               // 这里填写wifi
char pswd[] = "a1b1c199";                                 // 这里填写wifi码
IPAddress IRSenderIP(192, 168, WIFI_IP_P3, IRWIFI_IP_P4); // 红外发射设备ip地址
#define SEND_WAIT_TIME 5                                  // 5秒

WiFiManager wifi_manager;
int WiFi_RSSI; // WiFi信号强度
DS18B20 ds(2); // D4温度传感器

Ticker IRSender_online_Rcheck;
Ticker send_Timeout_Ticker;
Ticker one_sec_counter; // 一秒发送间隔计数
// Ticker tex_ir_BuffTicker;
// 中断标志
bool nowtemp_Refresh_flag = false;
bool IRSender_online_check_flag = false;
bool IRSender_online_check_Timeout_flag = false;
bool send_ACStatus_flag = false;
bool send_Timeout_flag = false;
bool send_again_flag = false;
bool IRsettingsSave_flag = false;
bool manual_send_flag = false; // 手动发送标志
// 状态标志
// bool ACAutoCtrl_flag = false;
bool lock_flag = true;         // 设置锁定
bool send_mode = 0;            // 0:自动发送，1：手动发送
bool one_sec_flag = false;     // 一秒发送间隔计数标志
bool btn_fan_tap_flag = false; // 用于整合发送btn_fan.print()
// 存放临时函数
std::vector<std::function<void()>> Blinker_app_functions;
// Blinker设置
BlinkerNumber num_temp("nowtemp");                 // 气温显示(app关闭时图表显示为前一分钟的温度)
BlinkerButton btn_refresh("btn-refresh");          // 刷新按钮
BlinkerText tex_ir("tex-ir");                      // 红外设备状态显示文本
BlinkerText tex_RSSI("tex-RSSI");                  // 红外设备状态显示文本
BlinkerButton btn_pwr("btn-pwr");                  // 空调开关
BlinkerButton btn_fan("btn-fan");                  // 风速
BlinkerButton btn_cool("btn-cool");                // 制冷
BlinkerButton btn_dry("btn-dry");                  // 干燥
BlinkerButton btn_hot("btn-hot");                  // 制热
BlinkerButton btn_auto("btn-auto");                // 自动
BlinkerButton btn_swing("btn-swing");              // 自动
BlinkerSlider slider_temp("ran-wen");              // 温度调节滑块
BlinkerButton btn_lock("btn-lock");                // 锁定开关
BlinkerSlider slider_temp_max("temp_max");         // 上限
BlinkerSlider slider_temp_min("temp_min");         // 下限
BlinkerSlider slider_tempCtrl_max("上限调节温度"); // 上限调节温度
BlinkerSlider slider_tempCtrl_min("下限调节温度"); // 下限调节温度
BlinkerSlider slider_tempCtrl_mid("中间温度");     // 中间调节温度
BlinkerButton btn_autotemp("btn-autotemp");        // 温度自动控制
BlinkerButton btn_sendmode("btn-sendmode");        // 手动发送模式
BlinkerButton btn_send("btn-send");                // 发送

// put需要发送到app的函数
void put_functions(std::function<void()> function)
{
    if (!one_sec_flag)
    {
        function();
        one_sec_flag = true;
        one_sec_counter.once(1, [&]()
                             { one_sec_flag = false; }); // 一秒发送间隔计数
        if (btn_fan_tap_flag)
        {
            btn_fan_tap_flag = false;
            btn_fan.print();
        }
    }
    else
    {
        Blinker_app_functions.push_back(function);
    }
}
// 如果过了一秒且Blinker_app_functions里有函数则执行
void check_Blinker_app_functions()
{
    if (!one_sec_flag && Blinker_app_functions.size() > 0)
    {
        for (size_t i = 0; i < Blinker_app_functions.size(); i++)
        {
            Blinker_app_functions[i]();
        }
        if (btn_fan_tap_flag)
        {
            btn_fan_tap_flag = false;
            btn_fan.print();
        }
        Blinker_app_functions.clear();
        one_sec_flag = true;
        one_sec_counter.once(1, [&]()
                             { one_sec_flag = false; }); // 一秒发送间隔计数
    }
}
// 查询红外发射设备在线状态
void IRSender_online_check()
{
    send_msg_doc.clear();
    send_msg_doc["cmd"] = "getState";
    UDPsend(&send_msg_doc, IRSenderIP);
    IRSender_online_Rcheck.once(SEND_WAIT_TIME, [&]()
                                { IRSender_online_check_Timeout_flag = true; });
    BLINKER_LOG("正在查询红外设备在线状态...");
}
// 获取WiFi信号强度
void get_WiFi_RSSI()
{
    WiFi_RSSI = WiFi.RSSI();
    int RSSI_pect = 0;
    if (WiFi_RSSI <= -100)
    {
        RSSI_pect = 0;
    }
    else if (WiFi_RSSI >= -50)
    {
        RSSI_pect = 100;
    }
    else
    {
        RSSI_pect = 2 * (WiFi_RSSI + 100);
    }
    if (WiFi_RSSI >= -55)
    {
        put_functions([&]()
                      {tex_RSSI.print((String)RSSI_pect+"%");
                      tex_RSSI.icon("fad fa-signal-alt"); });
    }
    else if (WiFi_RSSI >= -66)
    {
        put_functions([&]()
                      {tex_RSSI.print((String)RSSI_pect+"%");
                      tex_RSSI.icon("fad fa-signal-4"); });
    }
    else if (WiFi_RSSI >= -77)
    {
        put_functions([&]()
                      {tex_RSSI.print((String)RSSI_pect+"%");
                      tex_RSSI.icon("fad fa-signal-3"); });
    }
    else if (WiFi_RSSI >= -88)
    {
        put_functions([&]()
                      {tex_RSSI.print((String)RSSI_pect+"%");
                      tex_RSSI.icon("fad fa-signal-2"); });
    }
    else
    {
        put_functions([&]()
                      {tex_RSSI.print(RSSI_pect,"%");
                      tex_RSSI.icon("fad fa-signal-1"); });
    }
}
// 配置同步：本设备->APP
void sync_to_app()
{
    slider_temp.print((int)ACStatus["params"]["status"]["temperature"] + 16);
    slider_temp_max.print((float)ACAutoConfig["tempTrigger_up"] * 100);
    slider_temp_min.print((float)ACAutoConfig["tempTrigger_low"] * 100);
    slider_tempCtrl_max.print((int)ACAutoConfig["autotemp_up"]);
    slider_tempCtrl_min.print((int)ACAutoConfig["autotemp_low"]);
    slider_tempCtrl_mid.print((int)ACAutoConfig["autotemp_mid"]);
    btn_fan.text((String)ACStatus["params"]["status"]["speed"]);
    btn_lock.print(lock_flag ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
    btn_autotemp.print(ACAutoConfig["auto_ctrl"] == 1 ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
    btn_swing.text((int)ACStatus["params"]["status"]["swing"] ? "摆风关" : "摆风开");
    btn_swing.print((int)ACStatus["params"]["status"]["swing"] ? BLINKER_CMD_OFF : BLINKER_CMD_ON);
    btn_sendmode.print(send_mode ? BLINKER_CMD_ON : BLINKER_CMD_OFF);
    switch ((int)ACStatus["params"]["status"]["speed"])
    {
    case 0:
        btn_fan.text("自动");
        break;
    case 1:
        btn_fan.text("低速");
        break;
    case 2:
        btn_fan.text("中速");
        break;
    case 3:
        btn_fan.text("高速");
        break;
    default:
        btn_fan.text("风速调节出错");
        break;
    }
    btn_fan.print();
}
// udp信息处理
void msgHandle(JsonDocument *p_recv_msg_doc)
{
    serializeJsonPretty(*p_recv_msg_doc, Serial);
    Serial.println();

    JsonObject obj = p_recv_msg_doc->as<JsonObject>();
    String msg = obj["reply"];
    send_msg_doc.clear();
    if (msg.equalsIgnoreCase("online"))
    {
        IRSender_online_Rcheck.detach();
        IRSender_online = true;
        BLINKER_LOG("红外设备在线");
        put_functions([&]()
                      {tex_ir.color("#00FF00");
                        tex_ir.print("红外设备在线"); });
        // tex_ir_BuffTicker.once(1, sync_online_msg); //[]()
    }
    if (msg.equalsIgnoreCase("received"))
    {
        send_Timeout_Ticker.detach();
        IRSender_online_Rcheck.detach();
        if (!IRSender_online)
        {
            IRSender_online = true;
            put_functions([&]()
                          {tex_ir.color("#00FF00");
                        tex_ir.print("红外设备在线"); });
            // tex_ir_BuffTicker.once(1, []()
            //                        {tex_ir.color("#00FF00");
            //                         tex_ir.print("红外设备在线"); });
        }
        BLINKER_LOG("红外设备已收到指令");
        IRsettingsSave_flag = true;
    }
}
// 刷新按钮
void btn_refresh_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        nowtemp = ds.getTempC();
        BLINKER_LOG("Temperature is ", nowtemp, " C");
        IRSender_online_check_flag = true;
        get_WiFi_RSSI();
        put_functions([&]()
                      { sync_to_app();
                        num_temp.print(nowtemp); });
        BLINKER_LOG("刷新成功");
    }
}
// 空调开关
void btn_pwr_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
    {
        ACStatus["params"]["status"]["power"] = 0;
        send_ACStatus_flag = true;
        BLINKER_LOG("空调开");
        put_functions([&]()
                      {btn_pwr.text("开");
                        btn_pwr.print("on"); });
    }
    else if (state == BLINKER_CMD_OFF)
    {
        ACStatus["params"]["status"]["power"] = 1;
        send_ACStatus_flag = true;
        BLINKER_LOG("空调关");
        put_functions([&]()
                      {btn_pwr.text("关");
                        btn_pwr.print("off"); });
    }
}
// 风速
void btn_fan_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        int speed = (int)ACStatus["params"]["status"]["speed"] + 1;
        if (speed >= 4)
        {
            speed = 0;
        }
        ACStatus["params"]["status"]["speed"] = speed;
        send_ACStatus_flag = true;
        btn_fan_tap_flag = true;
        switch (speed)
        {
        case 0:
            put_functions([&]()
                          { btn_fan.text("自动"); });
            BLINKER_LOG("风速：自动");
            break;
        case 1:
            put_functions([&]()
                          { btn_fan.text("低速"); });
            BLINKER_LOG("风速：低速");
            break;
        case 2:
            put_functions([&]()
                          { btn_fan.text("中速"); });
            BLINKER_LOG("风速：中速");
            break;
        case 3:
            put_functions([&]()
                          { btn_fan.text("高速"); });
            BLINKER_LOG("风速：高速");
            break;
        default:
            put_functions([&]()
                          { btn_fan.text("风速调节出错"); });
            BLINKER_LOG("风速调节出错");
            break;
        }
        // btn_fan.print();
    }
}
// 制冷
void btn_cool_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        ACStatus["params"]["status"]["mode"] = 0;
        send_ACStatus_flag = true;
        put_functions([&]()
                      {btn_cool.textColor("#00d000");//无效
                        btn_cool.print(); });
        BLINKER_LOG("空调模式：制冷");
    }
}
// 干燥
void btn_dry_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        ACStatus["params"]["status"]["mode"] = 4;
        send_ACStatus_flag = true;
        put_functions([&]()
                      {btn_cool.textColor("#00d000");//无效
                        btn_cool.print(); });
        BLINKER_LOG("空调模式：干燥");
    }
}
// 制热
void btn_hot_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        ACStatus["params"]["status"]["mode"] = 1;
        send_ACStatus_flag = true;
        put_functions([&]()
                      {btn_cool.textColor("#00d000");//无效
                        btn_cool.print(); });
        BLINKER_LOG("空调模式：制热");
    }
}
// 自动
void btn_auto_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        ACStatus["params"]["status"]["mode"] = 2;
        send_ACStatus_flag = true;
        put_functions([&]()
                      {btn_cool.textColor("#00d000");//无效
                        btn_cool.print(); });
        BLINKER_LOG("空调模式：自动");
    }
}
// 摆风
void btn_swing_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
    {
        send_ACStatus_flag = true;
        ACStatus["params"]["status"]["swing"] = 0;
        put_functions([&]()
                      {btn_swing.text("摆风开");
                        btn_swing.print("on"); });
    }
    else if (state == BLINKER_CMD_OFF)
    {
        ACStatus["params"]["status"]["swing"] = 1;
        send_ACStatus_flag = true;
        put_functions([&]()
                      {btn_swing.text("摆风关");
                        btn_swing.print("off"); });
    }
}
// 温度调节滑块
void slider_temp_callback(int32_t value)
{
    if (ACAutoConfig["auto_ctrl"] == 0)
    {
        ACStatus["params"]["status"]["temperature"] = value - 16;
        send_ACStatus_flag = true;
        BLINKER_LOG("Temperature is ", nowtemp, " C");
    }
    else
    {
        put_functions([&]()
                      { slider_temp.print((int)ACStatus["params"]["status"]["temperature"] + 16); });
    }
}
// 自动调节触发上限
void slider_temp_max_callback(int32_t value)
{
    if (!lock_flag)
    {
        ACAutoConfig["tempTrigger_up"] = (double)value / 100;
        pre_ACAutoConfig = ACAutoConfig;
        BLINKER_LOG("触发上限:", (double)ACAutoConfig["tempTrigger_up"]);
        IRsettingsSave_flag = true;
    }
    else
    {
        slider_temp_max.print((double)pre_ACAutoConfig["tempTrigger_up"] * 100);
    }
}
// 自动调节触发下限
void slider_temp_min_callback(int32_t value)
{
    if (!lock_flag)
    {
        ACAutoConfig["tempTrigger_low"] = (double)value / 100;
        pre_ACAutoConfig = ACAutoConfig;
        BLINKER_LOG("触发下限:", (double)ACAutoConfig["tempTrigger_low"]);
        IRsettingsSave_flag = true;
    }
    else
    {
        slider_temp_min.print((double)pre_ACAutoConfig["tempTrigger_low"] * 100);
    }
}
// 自动控制温度：上
void slider_tempCtrl_max_callback(int32_t value)
{
    if (!lock_flag)
    {
        ACAutoConfig["autotemp_up"] = value;
        pre_ACAutoConfig = ACAutoConfig;
        IRsettingsSave_flag = true;
    }
    else
    {
        put_functions([&]()
                      { slider_tempCtrl_max.print((int)pre_ACAutoConfig["autotemp_up"]); });
    }
}
// 自动控制温度：下
void slider_tempCtrl_min_callback(int32_t value)
{
    if (!lock_flag)
    {
        ACAutoConfig["autotemp_low"] = value;
        pre_ACAutoConfig = ACAutoConfig;
        IRsettingsSave_flag = true;
    }
    else
    {
        put_functions([&]()
                      { slider_tempCtrl_min.print((int)pre_ACAutoConfig["autotemp_low"]); });
    }
}
// 自动控制温度：中
void slider_tempCtrl_mid_callback(int32_t value)
{
    if (!lock_flag)
    {
        ACAutoConfig["autotemp_mid"] = value;
        pre_ACAutoConfig = ACAutoConfig;
        IRsettingsSave_flag = true;
    }
    else
    {
        put_functions([&]()
                      { slider_tempCtrl_min.print((int)pre_ACAutoConfig["autotemp_mid"]); });
    }
}
// 自动控制开关
void btn_autotemp_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
    {
        put_functions([]()
                      {btn_autotemp.text("自动控制开");
                        btn_autotemp.print("on"); });
        ACAutoConfig["auto_ctrl"] = 1;
        BLINKER_LOG("自动控制开");
        IRsettingsSave();
    }
    else if (state == BLINKER_CMD_OFF)
    {
        put_functions([]()
                      {btn_autotemp.text("自动控制关");
                        btn_autotemp.print("off"); });
        ACAutoConfig["auto_ctrl"] = 0;
        BLINKER_LOG("自动控制关");
        IRsettingsSave();
    }
    IRsettingsSave_flag = true;
}
// 配置锁定
void btn_lock_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
    {
        lock_flag = true;
        put_functions([&]()
                      { btn_lock.print("on"); });
    }
    else if (state == BLINKER_CMD_OFF)
    {
        lock_flag = false;
        put_functions([&]()
                      { btn_lock.print("off"); });
    }
}
// 发送模式
void btn_sendmode_callback(const String &state)
{
    if (state == BLINKER_CMD_ON)
    {
        send_mode = 1;
        put_functions([&]()
                      { btn_sendmode.print("on"); });
    }
    else if (state == BLINKER_CMD_OFF)
    {
        send_mode = 0;
        send_ACStatus_flag = false;
        put_functions([&]()
                      { btn_sendmode.print("off"); });
    }
}
// 发送
void btn_send_callback(const String &state)
{
    if (state == BLINKER_CMD_BUTTON_TAP)
    {
        manual_send_flag = true;
    }
}
// 心跳包
void heartbeat()
{
    nowtemp_Refresh_flag = true;
    IRSender_online_check_flag = true;
    get_WiFi_RSSI();
}
// 图表数据上传云端
void dataStorage()
{
    nowtemp_Refresh_flag = true;
    IRSender_online_check_flag = true;
    Blinker.dataStorage("nowtemp", nowtemp);
    if (ACAutoConfig["auto_ctrl"] == 1)
        Blinker.dataStorage("autotemp", (int)((int)ACStatus["params"]["status"]["temperature"] + 16));
}
// blinker输入读取
void dataRead(const String &data)
{
    BLINKER_LOG("Blinker readString: ", data);
    uint32_t BlinkerTime = millis();
    if (data == "1")
    {
        Blinker.print("运行分钟：", BlinkerTime / 60000);
    }
    else
        Blinker.print("未知命令");
}
// 超时检查
void TimeoutCheck()
{
    if (IRSender_online_check_Timeout_flag)
    {
        IRSender_online_check_Timeout_flag = false;
        IRSender_online = false;
        BLINKER_LOG("红外设备离线!");
        put_functions([&]()
                      {tex_ir.color("#FF0000");
                        tex_ir.print("红外设备离线"); });
    }
    if (send_Timeout_flag)
    {
        send_Timeout_flag = false;
        IRSender_online = false;
        BLINKER_LOG("红外设备离线，指令未送达!\n系统将在设备上线时重新发送指令");
        put_functions([&]()
                      {tex_ir.color("#FF0000");
                        tex_ir.print("红外设备离线，指令未送达!"); });
        send_again_flag = true;
    }
}
// 刷新温度、查询在线状态、发送指令、保存设置
void OtherFlagCheck()
{
    if (nowtemp_Refresh_flag) // 刷新温度
    {
        nowtemp_Refresh_flag = false;
        float temp1 = ds.getTempC();
        if (temp1 > nowtemp + 10 || temp1 < nowtemp - 10)
        {
            put_functions([&]()
                          { num_temp.text("温度异常"); });
        }
        else
        {
            nowtemp = temp1;
            put_functions([&]()
                          { num_temp.print(nowtemp); });
        }
    }
    if (IRSender_online_check_flag) // 查询在线状态
    {
        IRSender_online_check_flag = false;
        IRSender_online_check();
    }
    if (send_ACStatus_flag && !send_mode) // 发送指令
    {
        send_ACStatus_flag = false;
        UDPsend(&ACStatus, IRSenderIP);
        send_Timeout_Ticker.detach();
        send_Timeout_Ticker.once(SEND_WAIT_TIME, [&]()
                                 { send_Timeout_flag = true; });
    }
    if (manual_send_flag) // 手动发送
    {
        manual_send_flag = false;
        send_ACStatus_flag = false;
        UDPsend(&ACStatus, IRSenderIP);
        send_Timeout_Ticker.detach();
        send_Timeout_Ticker.once(SEND_WAIT_TIME, [&]()
                                 { send_Timeout_flag = true; });
    }
    if (send_again_flag && IRSender_online) // 重发指令
    {
        send_again_flag = false;
        UDPsend(&ACStatus, IRSenderIP);
        send_Timeout_Ticker.detach();
        send_Timeout_Ticker.once(SEND_WAIT_TIME, [&]()
                                 { send_Timeout_flag = true; });
    }
    if (IRsettingsSave_flag) // 保存设置
    {
        IRsettingsSave_flag = false;
        IRsettingsSave();
    }
}
// 温度自动控制
void ACAutoCtrl()
{
    if (ACAutoConfig["auto_ctrl"] == 1)
    {
        int autotemp_up = (int)ACAutoConfig["autotemp_up"];
        int autotemp_low = (int)ACAutoConfig["autotemp_low"];
        int autotemp_mid = (int)ACAutoConfig["autotemp_mid"];
        if (nowtemp > (double)ACAutoConfig["tempTrigger_up"] && ACStatus["params"]["status"]["temperature"] != autotemp_up - 16)
        {
            ACStatus["params"]["status"]["temperature"] = autotemp_up - 16;
            send_ACStatus_flag = true;
            put_functions([=]()
                          { slider_temp.print(autotemp_up); });
            BLINKER_LOG("自动温度设置：", (String)ACAutoConfig["autotemp_up"], " C");
        }
        else if (nowtemp < (double)ACAutoConfig["tempTrigger_low"] && ACStatus["params"]["status"]["temperature"] != autotemp_low - 16)
        {
            ACStatus["params"]["status"]["temperature"] = autotemp_low - 16;
            send_ACStatus_flag = true;
            put_functions([=]()
                          { slider_temp.print(autotemp_low); });
            BLINKER_LOG("自动温度设置：", (String)ACAutoConfig["autotemp_low"], " C");
        }
        else if (ACStatus["params"]["status"]["temperature"] != autotemp_mid - 16 && autotemp_mid > 16) // autotemp_mid小于16不执行
        {
            ACStatus["params"]["status"]["temperature"] = autotemp_mid - 16;
            send_ACStatus_flag = true;
            put_functions([=]()
                          { slider_temp.print(autotemp_mid); });
            BLINKER_LOG("自动温度设置：", (String)ACAutoConfig["autotemp_mid"], " C");
        }
    }
}

void setup()
{
    Serial.begin(9600);
    // wifi设置
    wifi_manager.setSTAStaticIPConfig(IPAddress(192, 168, WIFI_IP_P3, WIFI_IP_P4), IPAddress(192, 168, WIFI_IP_P3, 1), IPAddress(255, 255, 255, 0), IPAddress(192, 168, WIFI_IP_P3, 1)); // 设置静态ip
    wifi_manager.autoConnect(ssid, pswd);
    wifi_manager.setWiFiAutoReconnect(true);
    wifi_manager.setConnectTimeout(20);
    // Blinker设置
    BLINKER_DEBUG.stream(Serial);
    Blinker.begin(auth, ssid, pswd);
    BLINKER_LOG("Resetting Now!");

    btn_refresh.attach(btn_refresh_callback);
    btn_pwr.attach(btn_pwr_callback);
    btn_fan.attach(btn_fan_callback);
    btn_cool.attach(btn_cool_callback);
    btn_dry.attach(btn_dry_callback);
    btn_hot.attach(btn_hot_callback);
    btn_auto.attach(btn_auto_callback);
    btn_swing.attach(btn_swing_callback);
    slider_temp.attach(slider_temp_callback);
    slider_temp_max.attach(slider_temp_max_callback);
    slider_temp_min.attach(slider_temp_min_callback);
    slider_tempCtrl_max.attach(slider_tempCtrl_max_callback);
    slider_tempCtrl_min.attach(slider_tempCtrl_min_callback);
    slider_tempCtrl_mid.attach(slider_tempCtrl_mid_callback);
    btn_lock.attach(btn_lock_callback);
    btn_autotemp.attach(btn_autotemp_callback);
    btn_sendmode.attach(btn_sendmode_callback);
    btn_send.attach(btn_send_callback);

    Blinker.attachHeartbeat(heartbeat);
    Blinker.attachData(dataRead);
    Blinker.attachDataStorage(dataStorage);

    Serial.print("Connected! IP address: ");
    BLINKER_LOG(WiFi.localIP().toString().c_str());
    BLINKER_LOG("UDP server on port %d", UDP_PORT);
    Udp.begin(UDP_PORT);
    // 其他初始化
    nowtemp = ds.getTempC();
    BLINKER_LOG("加载空调设置", IRsettingsLoad() ? "成功!" : "失败!!!");
    // 按住flash（D2为低电平）开机重构配置文件
    pinMode(D2, INPUT_PULLUP);
    if (ACStatus["cmd"] != "send" || !D2)
        BLINKER_LOG("重构配置文件", IRsettings_Rebuild() ? "成功!" : "失败!!!");
    if (ACAutoConfig["available"] != "true" || !D2)
        BLINKER_LOG("重构自动控制配置文件", ACAutoConfig_Rebuild() ? "成功!" : "失败!!!");

    pre_ACAutoConfig = ACAutoConfig;
    sync_to_app();
}
void loop()
{
    Blinker.run();
    /* UDP receive and handle */
    char *msg = udpRecive();
    if (msg)
    {
        udp_msg_doc.clear();
        DeserializationError error = deserializeJson(udp_msg_doc, msg);
        if (error)
            Serial.printf("Failed to parse udp message!!!");
        msgHandle(&udp_msg_doc);
    }
    TimeoutCheck();
    OtherFlagCheck();
    ACAutoCtrl();
    check_Blinker_app_functions();

    yield();
}