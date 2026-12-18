#include "ecbspeed_mqtt.h"
#include <WiFi.h>
#include <PubSubClient.h> // classic PubSubClient library

const char *mqtt_help_text =
    "mqtt       : MQTT client module\r\n"
    "mqtt.init(host, port)   : Configure MQTT broker host and port\r\n"
    "mqtt.connect(client_id, [user], [pass]) : Connect to the broker\r\n"
    "mqtt.publish(topic, payload, [retained]) : Publish a message (returns bool)\r\n"
    "mqtt.subscribe(topic)   : Subscribe to a topic\r\n"
    "mqtt.unsubscribe(topic) : Unsubscribe from a topic\r\n"
    "mqtt.onMessage(fn)      : Set Lua callback function for received messages : fn(topic, payload)\r\n"
    "mqtt.disconnect()       : Disconnect from the broker";

static WiFiClient espClient;
static PubSubClient mqttClient(espClient);

static String mqtt_host = "";
static uint16_t mqtt_port = 1883;

static int lua_cb_message_ref = LUA_NOREF;

// Internal C++ callback invoked when an MQTT message is received
static void mqtt_internal_callback(char *topic, byte *payload, unsigned int length)
{
  TRACE(TL_DEBUG, "MQTT message received on %s (%u bytes).", topic, length);

  if (lua_cb_message_ref == LUA_NOREF)
    return;

  // Get the global Lua state
  lua_State *L = get_global_lua_state();
  if (!L)
    return;

  lua_rawgeti(L, LUA_REGISTRYINDEX, lua_cb_message_ref);
  if (lua_isfunction(L, -1))
  {
    lua_pushstring(L, topic);

    // Binary payload kept as is (NUL bytes included), no copy on the stack
    lua_pushlstring(L, (const char *)payload, length);

    callLuaFunction(L, 2, 0);
  }
  else
  {
    lua_pop(L, 1);
  }
}

static int lua_mqtt_init(lua_State *L)
{
  mqtt_host = luaL_checkstring(L, 1);
  mqtt_port = (uint16_t)luaL_optinteger(L, 2, 1883);

  mqttClient.setServer(mqtt_host.c_str(), mqtt_port);
  mqttClient.setCallback(mqtt_internal_callback);
  TRACE(TL_INFO, "MQTT broker set to %s:%u.", mqtt_host.c_str(), (unsigned int)mqtt_port);

  return push_success_result(L);
}

static int lua_mqtt_connect(lua_State *L)
{
  const char *client_id = luaL_checkstring(L, 1);
  const char *user = luaL_optstring(L, 2, NULL);
  const char *pass = luaL_optstring(L, 3, NULL);

  bool connected = false;
  if (user && pass)
  {
    connected = mqttClient.connect(client_id, user, pass);
  }
  else
  {
    connected = mqttClient.connect(client_id);
  }

  if (connected)
  {
    TRACE(TL_INFO, "Connected to MQTT broker %s:%u as %s.", mqtt_host.c_str(), (unsigned int)mqtt_port, client_id);
    return push_success_result(L);
  }
  else
  {
    char err_msg[64];
    snprintf(err_msg, sizeof(err_msg), "Connection failed, state: %d", mqttClient.state());
    return push_error_result(L, err_msg);
  }
}

static int lua_mqtt_publish(lua_State *L)
{
  if (!mqttClient.connected())
  {
    return push_error_result(L, "Not connected to MQTT broker");
  }

  const char *topic = luaL_checkstring(L, 1);
  size_t payload_len = 0;
  const char *payload = luaL_checklstring(L, 2, &payload_len); // binary accepted
  bool retained = lua_toboolean(L, 3);

  bool success = mqttClient.publish(topic, (const uint8_t *)payload, (unsigned int)payload_len, retained);
  if (success)
  {
    TRACE(TL_DEBUG, "MQTT published to %s (%u bytes, retained=%s).", topic, (unsigned int)payload_len, retained ? "true" : "false");
    return push_success_result(L);
  }
  else
  {
    return push_error_result(L, "Publish failed");
  }
}

static int lua_mqtt_subscribe(lua_State *L)
{
  if (!mqttClient.connected())
  {
    return push_error_result(L, "Not connected to MQTT broker");
  }

  const char *topic = luaL_checkstring(L, 1);
  if (mqttClient.subscribe(topic))
  {
    TRACE(TL_INFO, "Subscribed to MQTT topic %s.", topic);
    return push_success_result(L);
  }
  else
  {
    return push_error_result(L, "Subscribe failed");
  }
}

static int lua_mqtt_unsubscribe(lua_State *L)
{
  if (!mqttClient.connected())
  {
    return push_error_result(L, "Not connected to MQTT broker");
  }

  const char *topic = luaL_checkstring(L, 1);
  if (mqttClient.unsubscribe(topic))
  {
    TRACE(TL_INFO, "Unsubscribed from MQTT topic %s.", topic);
    return push_success_result(L);
  }
  else
  {
    return push_error_result(L, "Unsubscribe failed");
  }
}

static int lua_mqtt_on_message(lua_State *L)
{
  if (lua_isfunction(L, 1))
  {
    // Release the old reference if any
    if (lua_cb_message_ref != LUA_NOREF)
    {
      luaL_unref(L, LUA_REGISTRYINDEX, lua_cb_message_ref);
    }
    // Store the new Lua function in the registry
    lua_pushvalue(L, 1);
    lua_cb_message_ref = luaL_ref(L, LUA_REGISTRYINDEX);
    TRACE(TL_INFO, "MQTT message callback registered.");
    return push_success_result(L);
  }
  return push_error_result(L, "Argument must be a function");
}

bool processMqtt(void)
{
  if (mqttClient.connected())
  {
    mqttClient.loop();
    return true;
  }
  return false;  
}

static int lua_mqtt_disconnect(lua_State *L)
{
  mqttClient.disconnect();
  TRACE(TL_INFO, "Disconnected from MQTT broker.");
  return push_success_result(L);
}

// Stops the mqtt system task: disconnects and releases the onMessage callback
void stopMqtt(void)
{
  if (mqttClient.connected())
  {
    mqttClient.disconnect();
    TRACE(TL_INFO, "Disconnected from MQTT broker.");
  }
  if (lua_cb_message_ref != LUA_NOREF)
  {
    lua_State *L = get_global_lua_state();
    if (L)
      luaL_unref(L, LUA_REGISTRYINDEX, lua_cb_message_ref);
    lua_cb_message_ref = LUA_NOREF;
  }
}

// clang-format off
static const luaL_Reg mqtt_lib[] = 
{
    {"init",        lua_mqtt_init},
    {"connect",     lua_mqtt_connect},
    {"publish",     lua_mqtt_publish},
    {"subscribe",   lua_mqtt_subscribe},
    {"unsubscribe", lua_mqtt_unsubscribe},
    {"onMessage",   lua_mqtt_on_message},
    {"disconnect",  lua_mqtt_disconnect},
    {NULL, NULL}
};
// clang-format on

void luaRegisterMqtt(lua_State *L)
{
  luaL_newlib(L, mqtt_lib);
  lua_setglobal(L, "mqtt");
}