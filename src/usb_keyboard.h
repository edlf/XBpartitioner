#ifndef USB_KEYBOARD_H_
#define USB_KEYBOARD_H_

#include <xtl.h>

// What a key does as a controller's button, see GamepadInput
struct KeyButton
{
    BYTE key;
    int digital;
    int analog;
};

// A USB keyboard, in any port and at any time. Its keys act as a controller's
// buttons; while typing, the ones that write something only write.
class UsbKeyboard
{
  public:
    UsbKeyboard();

    // At startup, once the devices are enumerated
    void Start();
    // Once per read of the controllers: takes the next thing that happened,
    // one at a time, so a quick press is never missed
    void Update();
    void SetTyping(bool typing);

    const KeyButton &Held() const
    {
        return m_held;
    }
    // The character just typed, '\b' to delete one, 0 if none
    char TypedCharacter() const
    {
        return m_typed;
    }

  private:
    void UpdateConnection();
    void OpenPresent();
    void Close();
    void HandleKey(const XINPUT_DEBUG_KEYSTROKE &key);

    HANDLE m_device;
    int m_port;
    bool m_typing;
    KeyButton m_held;
    char m_typed;
};

#endif // USB_KEYBOARD_H_
