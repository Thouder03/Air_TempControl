#include "Json.h"

JsonDocument ACStatus;     // 空调状态
JsonDocument ACAutoConfig; // 空调温度自动调节配置
JsonDocument pre_ACAutoConfig;
JsonDocument send_msg_doc;
JsonDocument ReplyBuffer; // 返回
JsonDocument udp_msg_doc;

char incomingPacket[255]; // buffer for incoming packets

bool IRSender_online = false; // 红外发射设备在线状态
float nowtemp;                // 气温
WiFiUDP Udp;
// // 触发后调节温度
// int autotemp_up;
// int autotemp_low;
// // 触发温度
// float tempTrigger_up;
// float tempTrigger_low;

void initReplyBuffer()
{
    ReplyBuffer["ReceiveCheck"] = "false";
    ReplyBuffer["OnlineCheck"] = "false";
}
// udp发送
bool UDPsend(JsonDocument *doc, IPAddress ip)
{
    Serial.print("send message to ");
    Serial.println(ip.toString().c_str());
    // serializeJsonPretty(*doc, Serial);//显示发送的东西
    // Serial.println();
    Udp.beginPacket(ip, UDP_PORT);
    serializeJson(*doc, Udp);
    return Udp.endPacket();
}
bool returnUDP(JsonDocument *doc)
{
    Serial.print("return message to ");
    Serial.println(Udp.remoteIP().toString().c_str());
    Udp.beginPacket(Udp.remoteIP(), UDP_PORT);
    serializeJson(*doc, Udp);
    return Udp.endPacket();
}
// udp接收处理
char *udpRecive()
{
    int packetSize = Udp.parsePacket();
    if (packetSize)
    {
        /* receive incoming UDP packets */
        Serial.printf("Received %d bytes from %s, port %d\n", packetSize, Udp.remoteIP().toString().c_str(), Udp.remotePort());
        int len = Udp.read(incomingPacket, 255);
        if (len > 0)
        {
            incomingPacket[len] = 0;
        }
        return incomingPacket;
    }
    return nullptr;
}
// 重构设置文件
bool IRsettings_Rebuild()
{
    ACStatus["cmd"] = "send";
    JsonObject params = ACStatus["params"].to<JsonObject>();
    JsonObject params_status = params["status"].to<JsonObject>();
    params_status["power"] = 1;       // 关机
    params_status["temperature"] = 5; // 25度
    params_status["mode"] = 0;        // 制冷
    params_status["swing"] = 1;       // 上下摆风：关
    params_status["direction"] = 0;   // 方向：无用指令
    params_status["speed"] = 0;       // 风速：自动
    params["file"] = "new_ac_10012";
    params["signal"] = "IR";
    params["type"] = "status";
    ACStatus.shrinkToFit(); // optional
    Serial.println("正在重构配置文件...");
    serializeJsonPretty(ACStatus, Serial);
    Serial.println();
    return IRsettingsSave();
}
// 重构配置文件
bool ACAutoConfig_Rebuild()
{
    ACAutoConfig["available"] = "true";
    ACAutoConfig["auto_ctrl"] = 0; // 0为不开启
    ACAutoConfig["autotemp_up"] = 25;
    ACAutoConfig["autotemp_mid"] = 15; // 15表无效
    ACAutoConfig["autotemp_low"] = 24;
    ACAutoConfig["tempTrigger_up"] = 25.11;
    ACAutoConfig["tempTrigger_low"] = 24.11;
    ACAutoConfig.shrinkToFit(); // optional
    Serial.println("正在重构自动控制配置文件...");
    pre_ACAutoConfig = ACAutoConfig;
    serializeJsonPretty(ACAutoConfig, Serial);
    Serial.println();
    return IRsettingsSave();
}
// 保存配置文件
bool IRsettingsSave()
{
    Serial.println("Save IRConfig");
    File cache = LittleFS.open("/acstatus", "w");
    if (!cache || (serializeJson(ACStatus, cache) == 0))
    {
        Serial.println("ERROR: Failed to save acstatus file!!!");
        cache.close();
        return false;
    }
    cache.close();
    File cache1 = LittleFS.open("/ACAutoConfig", "w");
    if (!cache1 || (serializeJson(ACAutoConfig, cache1) == 0))
    {
        Serial.println("ERROR: Failed to save ACAutoConfig file!!!");
        cache1.close();
        return false;
    }
    cache1.close();
    return true;
}
// 配置文件加载
bool IRsettingsLoad()
{
    LittleFS.begin();
    int ret = false;
    FSInfo64 info;
    LittleFS.info64(info);
    Serial.println("fs total bytes = " + info.totalBytes);
    if (LittleFS.exists("/acstatus"))
    {
        File cache = LittleFS.open("/acstatus", "r");
        Serial.println("存在配置文件，正在加载中...");
        if (!cache)
        {
            Serial.println("Failed to read acstatus file");
            return ret;
        }
        if (cache.size() > 0)
        {
            DeserializationError error = deserializeJson(ACStatus, cache);
            serializeJsonPretty(ACStatus, Serial);
            Serial.println();
            if (error)
            {
                Serial.printf("ERROR: Failed to load acstatus settings!!!\n");
                Serial.printf("errer: %s\n", error.c_str());
                return ret;
            }
        }
        cache.close();
    }
    else
    {
        ACStatus["cmd"] = "send";
        JsonObject params = ACStatus["params"].to<JsonObject>();
        JsonObject params_status = params["status"].to<JsonObject>();
        params_status["power"] = 1;       // 关机
        params_status["temperature"] = 5; // 25度
        params_status["mode"] = 0;        // 制冷
        params_status["swing"] = 1;       // 上下摆风：关
        params_status["direction"] = 0;   // 方向：无用指令
        params_status["speed"] = 0;       // 风速：自动
        params["file"] = "new_ac_10012";
        params["signal"] = "IR";
        params["type"] = "status";
        Serial.println("没有找到红外发射器配置文件，已新建一个：");
        ACStatus.shrinkToFit();
        serializeJsonPretty(ACStatus, Serial);
        Serial.println();
        return IRsettingsSave();
    }
    if (LittleFS.exists("/ACAutoConfig"))
    {
        File cache = LittleFS.open("/ACAutoConfig", "r");
        Serial.println("存在配置文件，正在加载中...");
        if (!cache)
        {
            Serial.println("Failed to read ACAutoConfig file");
            return ret;
        }
        if (cache.size() > 0)
        {
            DeserializationError error = deserializeJson(ACAutoConfig, cache);
            serializeJsonPretty(ACAutoConfig, Serial);
            Serial.println();
            if (error)
            {
                Serial.printf("ERROR: Failed to load ACAutoConfig settings!!!\n");
                Serial.printf("errer: %s\n", error.c_str());
                return ret;
            }
        }
        pre_ACAutoConfig = ACAutoConfig;
        cache.close();
    }
    else
    {
        ACAutoConfig["available"] = "true";
        ACAutoConfig["auto_ctrl"] = 0;
        ACAutoConfig["autotemp_up"] = 25;
        ACAutoConfig["autotemp_mid"] = 15; // 15表无效
        ACAutoConfig["autotemp_low"] = 24;
        ACAutoConfig["tempTrigger_up"] = 25.11;
        ACAutoConfig["tempTrigger_low"] = 24.11;
        ACAutoConfig.shrinkToFit(); // optional
        Serial.println("没有找到自动控制配置文件，已新建一个：");
        pre_ACAutoConfig = ACAutoConfig;
        serializeJsonPretty(ACAutoConfig, Serial);
        Serial.println();
        return IRsettingsSave();
    }
    ret = true;
    return ret;
}

struct lei
{
    std::vector<void (*)()> function;
};
