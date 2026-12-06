#pragma once

#include <array>

namespace mth
{

class App;

// Dedicated AP connect window: Server/Slot/Password fields, a Connect<->Disconnect button
// and the client settings. Reads connection and settings truth from App each frame; owns neither.
class LoginWindow
{
  public:
    explicit LoginWindow(App &app);

    LoginWindow(const LoginWindow &) = delete;
    LoginWindow &operator=(const LoginWindow &) = delete;

    void draw(bool login_open);

  private:
    App &app_;
    std::array<char, 256> server_{}; // "host:port"
    std::array<char, 128> slot_{};
    std::array<char, 128> password_{};
};

} // namespace mth
