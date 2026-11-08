#ifndef HALMET_DISPLAY_MODBUS_H_
#define HALMET_DISPLAY_MODBUS_H_

namespace halmet {
namespace modbus { class RuntimeBackend; }
modbus::RuntimeBackend& display_modbus_backend();
bool start_display_modbus();
void update_display_modbus();
}  // namespace halmet

#endif
