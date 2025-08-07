#ifndef Json_H
#define Json_H
#define UDP_PORT 4210

#include <ArduinoJson.h>
#include <LittleFS.h>
#include <WiFiUdp.h>
#include <Ticker.h>
#include <vector>

extern JsonDocument ACStatus;     // 空调状态
extern JsonDocument ACAutoConfig; // 空调温度自动调节配置
extern JsonDocument pre_ACAutoConfig;
extern JsonDocument send_msg_doc;
extern JsonDocument ReplyBuffer; // 返回
extern JsonDocument udp_msg_doc;

extern char incomingPacket[255]; // buffer for incoming packets

extern bool IRSender_online; // 红外发射设备在线状态
extern float nowtemp;        // 气温
extern WiFiUDP Udp;
extern IPAddress IRSenderIP;

/* 保存配置信息 */
bool IRsettingsSave();
// udp发送信息
bool UDPsend(JsonDocument *doc, IPAddress ip);
bool returnUDP(JsonDocument *doc);

char *udpRecive();
bool SendIR();
bool IRsettings_Rebuild();
bool ACAutoConfig_Rebuild();

bool IRsettingsLoad();
#endif