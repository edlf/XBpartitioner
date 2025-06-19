#include "usb_keyboard.h"
#include "array_length.h"

static const DWORD KEY_QUEUE_SIZE = 64;
static const DWORD KEY_REPEAT_DELAY_MS = 400;
static const DWORD KEY_REPEAT_INTERVAL_MS = 50;

// What the driver calls the numeric keypad's Enter
static const BYTE KEYPAD_ENTER = VK_SEPARATOR;

static const KeyButton NO_KEY = {0, 0, -1};

static const KeyButton g_MenuKeys[] = {
    {VK_UP, XINPUT_GAMEPAD_DPAD_UP, -1},
    {VK_DOWN, XINPUT_GAMEPAD_DPAD_DOWN, -1},
    {VK_LEFT, XINPUT_GAMEPAD_DPAD_LEFT, -1},
    {VK_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT, -1},
    {VK_RETURN, 0, XINPUT_GAMEPAD_A},
    {KEYPAD_ENTER, 0, XINPUT_GAMEPAD_A},
    {VK_ESCAPE, 0, XINPUT_GAMEPAD_B},
    {VK_BACK, 0, XINPUT_GAMEPAD_B},
    {VK_SPACE, 0, XINPUT_GAMEPAD_X},
    {VK_TAB, XINPUT_GAMEPAD_BACK, -1},
    {VK_F1, XINPUT_GAMEPAD_START, -1},
    {VK_APPS, XINPUT_GAMEPAD_START, -1},
    {VK_PRIOR, 0, XINPUT_GAMEPAD_LEFT_TRIGGER},
    {VK_NEXT, 0, XINPUT_GAMEPAD_RIGHT_TRIGGER},
    {'A', 0, XINPUT_GAMEPAD_A},
    {'B', 0, XINPUT_GAMEPAD_B},
    {'X', 0, XINPUT_GAMEPAD_X},
    {'Y', 0, XINPUT_GAMEPAD_Y},
    {'I', 0, XINPUT_GAMEPAD_BLACK},
};

// Enter finishes the text instead of pressing the selected key
static const KeyButton g_TypingKeys[] = {
    {VK_UP, XINPUT_GAMEPAD_DPAD_UP, -1},
    {VK_DOWN, XINPUT_GAMEPAD_DPAD_DOWN, -1},
    {VK_LEFT, XINPUT_GAMEPAD_DPAD_LEFT, -1},
    {VK_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT, -1},
    {VK_RETURN, XINPUT_GAMEPAD_START, -1},
    {KEYPAD_ENTER, XINPUT_GAMEPAD_START, -1},
    {VK_ESCAPE, 0, XINPUT_GAMEPAD_B},
};

static KeyButton find_key(const KeyButton *keys, size_t count, BYTE key)
{
    for (size_t i = 0; i < count; i++)
    {
        if (keys[i].key == key)
        {
            return keys[i];
        }
    }
    return NO_KEY;
}

UsbKeyboard::UsbKeyboard() : m_device(NULL), m_port(0), m_typing(false), m_held(NO_KEY), m_typed(0)
{
}

void UsbKeyboard::Start()
{
    XINPUT_DEBUG_KEYQUEUE_PARAMETERS queue;
    queue.dwFlags = XINPUT_DEBUG_KEYQUEUE_FLAG_KEYDOWN | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYREPEAT | XINPUT_DEBUG_KEYQUEUE_FLAG_KEYUP;
    queue.dwQueueSize = KEY_QUEUE_SIZE;
    queue.dwRepeatDelay = KEY_REPEAT_DELAY_MS;
    queue.dwRepeatInterval = KEY_REPEAT_INTERVAL_MS;
    if (XInputDebugInitKeyboardQueue(&queue) == ERROR_SUCCESS)
    {
        OpenPresent();
    }
}

// The library handles one at a time: the first one there is
void UsbKeyboard::OpenPresent()
{
    const DWORD present = XGetDevices(XDEVICE_TYPE_DEBUG_KEYBOARD);
    for (int port = 0; port < XGetPortCount() && m_device == NULL; port++)
    {
        if (present & (1 << port))
        {
            m_device = XInputOpen(XDEVICE_TYPE_DEBUG_KEYBOARD, port, XDEVICE_NO_SLOT, NULL);
            m_port = port;
        }
    }
}

void UsbKeyboard::Close()
{
    XInputClose(m_device);
    m_device = NULL;
    m_held = NO_KEY;
}

void UsbKeyboard::UpdateConnection()
{
    DWORD inserted = 0;
    DWORD removed = 0;
    if (!XGetDeviceChanges(XDEVICE_TYPE_DEBUG_KEYBOARD, &inserted, &removed))
    {
        return;
    }
    if (m_device != NULL && (removed & (1 << m_port)))
    {
        Close();
    }
    OpenPresent();
}

void UsbKeyboard::Update()
{
    m_typed = 0;
    UpdateConnection();
    XINPUT_DEBUG_KEYSTROKE key;
    if (m_device != NULL && XInputDebugGetKeystroke(&key) == ERROR_SUCCESS)
    {
        HandleKey(key);
    }
}

void UsbKeyboard::HandleKey(const XINPUT_DEBUG_KEYSTROKE &key)
{
    if (key.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_KEYUP)
    {
        m_held = (key.VirtualKey == m_held.key) ? NO_KEY : m_held;
        return;
    }
    // Only deleting repeats: a release that got lost would fill the text
    if ((key.Flags & XINPUT_DEBUG_KEYSTROKE_FLAG_REPEAT) != 0 && key.Ascii != '\b')
    {
        return;
    }
    const bool writes = (key.Ascii >= ' ' && key.Ascii <= '~') || key.Ascii == '\b';
    if (m_typing && writes)
    {
        m_typed = key.Ascii;
        return;
    }
    m_held = m_typing ? find_key(g_TypingKeys, ArrayLength(g_TypingKeys), key.VirtualKey) : find_key(g_MenuKeys, ArrayLength(g_MenuKeys), key.VirtualKey);
}

void UsbKeyboard::SetTyping(bool typing)
{
    m_typing = typing;
}
