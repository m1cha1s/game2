#include "platform.h"

#include "game.c"
#include "ui.c"
#include "vulkan_renderer.c"
#include "common.c"

#if defined(__OBJC__) && __has_feature(objc_arc)
#error "Can't compile as objective-c code!"
#endif

// ABI is a bit different between platforms
#ifdef __arm64__
#define abi_objc_msgSend_stret objc_msgSend
#else
#define abi_objc_msgSend_stret objc_msgSend_stret
#endif
#ifdef __i386__
#define abi_objc_msgSend_fpret objc_msgSend_fpret
#else
#define abi_objc_msgSend_fpret objc_msgSend
#endif

#define objc_msgSendSuper_t(RET, ...) ((RET(*)(struct objc_super*, SEL, ##__VA_ARGS__))objc_msgSendSuper)
#define objc_msgSend_t(RET, ...) ((RET(*)(id, SEL, ##__VA_ARGS__))objc_msgSend)
#define objc_msgSend_stret_t(RET, ...) ((RET(*)(id, SEL, ##__VA_ARGS__))abi_objc_msgSend_stret)
#define objc_msgSend_id objc_msgSend_t(id)
#define objc_msgSend_void objc_msgSend_t(void)
#define objc_msgSend_void_id objc_msgSend_t(void, id)
#define objc_msgSend_void_bool objc_msgSend_t(void, bool)

#define sel(NAME) sel_registerName(NAME)
#define class(NAME) ((id)objc_getClass(NAME))
#define makeClass(NAME, SUPER) objc_allocateClassPair((Class)objc_getClass(SUPER), NAME, 0)

// Check here to get the signature right: https://nshipster.com/type-encodings/
#define addMethod(CLASS, NAME, IMPL, SIGNATURE)                       \
if (!class_addMethod(CLASS, sel(NAME), (IMP)(IMPL), (SIGNATURE))) \
assert(false)

#define addIvar(CLASS, NAME, SIZE, SIGNATURE)                           \
if (!class_addIvar(CLASS, NAME, SIZE, rint(log2(SIZE)), SIGNATURE)) \
assert(false)

#define objc_alloc(CLASS) objc_msgSend_id(class(CLASS), sel("alloc"))

#if __LP64__ || NS_BUILD_32_LIKE_64
#define NSIntegerEncoding "q"
#define NSUIntegerEncoding "L"
#else
#define NSIntegerEncoding "i"
#define NSUIntegerEncoding "I"
#endif

#include <string.h>
#include <sys/mman.h>

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>

#include <QuartzCore/CAMetalLayer.h>
#include <vulkan/vulkan.h>
#include <vulkan/vulkan_metal.h>
#include <vulkan/vulkan_macos.h>

#include <IOKit/hid/IOHIDManager.h>
#include <IOKit/hid/IOHIDKeys.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/usb/USBSpec.h>

#include <objc/NSObjCRuntime.h>
#include <objc/message.h>
#include <objc/objc.h>
#include <objc/runtime.h>

#include <mach/clock.h>
#include <mach/mach.h>

#include <CoreGraphics/CGBase.h>
#include <CoreGraphics/CGGeometry.h>
typedef CGPoint NSPoint;
typedef CGSize NSSize;
typedef CGRect NSRect;

#define NSTrackingMouseEnteredAndExited 1
#define NSTrackingActiveInKeyWindow 0x20
#define NSTrackingInVisibleRect 0x200

enum {
    NSKeyDown = 10,
    NSKeyDownMask = 1 << NSKeyDown,
    NSKeyUp = 11,
    NSKeyUpMask = 1 << NSKeyUp,
};

// from Carbon HIToolbox/Events.h
enum {
    kVK_ANSI_A = 0x00,
    kVK_ANSI_S = 0x01,
    kVK_ANSI_D = 0x02,
    kVK_ANSI_F = 0x03,
    kVK_ANSI_H = 0x04,
    kVK_ANSI_G = 0x05,
    kVK_ANSI_Z = 0x06,
    kVK_ANSI_X = 0x07,
    kVK_ANSI_C = 0x08,
    kVK_ANSI_V = 0x09,
    kVK_ANSI_B = 0x0B,
    kVK_ANSI_Q = 0x0C,
    kVK_ANSI_W = 0x0D,
    kVK_ANSI_E = 0x0E,
    kVK_ANSI_R = 0x0F,
    kVK_ANSI_Y = 0x10,
    kVK_ANSI_T = 0x11,
    kVK_ANSI_1 = 0x12,
    kVK_ANSI_2 = 0x13,
    kVK_ANSI_3 = 0x14,
    kVK_ANSI_4 = 0x15,
    kVK_ANSI_6 = 0x16,
    kVK_ANSI_5 = 0x17,
    kVK_ANSI_Equal = 0x18,
    kVK_ANSI_9 = 0x19,
    kVK_ANSI_7 = 0x1A,
    kVK_ANSI_Minus = 0x1B,
    kVK_ANSI_8 = 0x1C,
    kVK_ANSI_0 = 0x1D,
    kVK_ANSI_RightBracket = 0x1E,
    kVK_ANSI_O = 0x1F,
    kVK_ANSI_U = 0x20,
    kVK_ANSI_LeftBracket = 0x21,
    kVK_ANSI_I = 0x22,
    kVK_ANSI_P = 0x23,
    kVK_ANSI_L = 0x25,
    kVK_ANSI_J = 0x26,
    kVK_ANSI_Quote = 0x27,
    kVK_ANSI_K = 0x28,
    kVK_ANSI_Semicolon = 0x29,
    kVK_ANSI_Backslash = 0x2A,
    kVK_ANSI_Comma = 0x2B,
    kVK_ANSI_Slash = 0x2C,
    kVK_ANSI_N = 0x2D,
    kVK_ANSI_M = 0x2E,
    kVK_ANSI_Period = 0x2F,
    kVK_ANSI_Grave = 0x32,
    kVK_ANSI_KeypadDecimal = 0x41,
    kVK_ANSI_KeypadMultiply = 0x43,
    kVK_ANSI_KeypadPlus = 0x45,
    kVK_ANSI_KeypadClear = 0x47,
    kVK_ANSI_KeypadDivide = 0x4B,
    kVK_ANSI_KeypadEnter = 0x4C,
    kVK_ANSI_KeypadMinus = 0x4E,
    kVK_ANSI_KeypadEquals = 0x51,
    kVK_ANSI_Keypad0 = 0x52,
    kVK_ANSI_Keypad1 = 0x53,
    kVK_ANSI_Keypad2 = 0x54,
    kVK_ANSI_Keypad3 = 0x55,
    kVK_ANSI_Keypad4 = 0x56,
    kVK_ANSI_Keypad5 = 0x57,
    kVK_ANSI_Keypad6 = 0x58,
    kVK_ANSI_Keypad7 = 0x59,
    kVK_ANSI_Keypad8 = 0x5B,
    kVK_ANSI_Keypad9 = 0x5C,
    kVK_Return = 0x24,
    kVK_Tab = 0x30,
    kVK_Space = 0x31,
    kVK_Delete = 0x33,
    kVK_Escape = 0x35,
    kVK_Command = 0x37,
    kVK_Shift = 0x38,
    kVK_CapsLock = 0x39,
    kVK_Option = 0x3A,
    kVK_Control = 0x3B,
    kVK_RightShift = 0x3C,
    kVK_RightOption = 0x3D,
    kVK_RightControl = 0x3E,
    kVK_Function = 0x3F,
    kVK_F17 = 0x40,
    kVK_VolumeUp = 0x48,
    kVK_VolumeDown = 0x49,
    kVK_Mute = 0x4A,
    kVK_F18 = 0x4F,
    kVK_F19 = 0x50,
    kVK_F20 = 0x5A,
    kVK_F5 = 0x60,
    kVK_F6 = 0x61,
    kVK_F7 = 0x62,
    kVK_F3 = 0x63,
    kVK_F8 = 0x64,
    kVK_F9 = 0x65,
    kVK_F11 = 0x67,
    kVK_F13 = 0x69,
    kVK_F16 = 0x6A,
    kVK_F14 = 0x6B,
    kVK_F10 = 0x6D,
    kVK_F12 = 0x6F,
    kVK_F15 = 0x71,
    kVK_Help = 0x72,
    kVK_Home = 0x73,
    kVK_PageUp = 0x74,
    kVK_ForwardDelete = 0x75,
    kVK_F4 = 0x76,
    kVK_End = 0x77,
    kVK_F2 = 0x78,
    kVK_PageDown = 0x79,
    kVK_F1 = 0x7A,
    kVK_LeftArrow = 0x7B,
    kVK_RightArrow = 0x7C,
    kVK_DownArrow = 0x7D,
    kVK_UpArrow = 0x7E
};

enum {
    NSWindowStyleMaskTitled = 1 << 0,
    NSWindowStyleMaskClosable =  1 << 1,
    NSWindowStyleMaskMiniaturizable = 1 << 2,
    NSWindowStyleMaskResizable = 1 << 3,
    NSWindowStyleRegular = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskMiniaturizable | NSWindowStyleMaskResizable,
    NSWindowStyleMaskFullSizeContentView = 1 << 15,
};

enum {
    WF_FILL = 1 << 0,
    WF_FULLSCREEN = 1 << 1,
    WF_RETINA = 1 << 2,
};

const NSUInteger NSAllEventMask = NSUIntegerMax;

extern id NSApp;
extern id const NSDefaultRunLoopMode;

#define NSApplicationActivationPolicyRegular 0

#define GAME_JOYSTICK_RUNLOOP_MODE CFSTR("GAMEjoystick")

b32 shouldTerminate = 0;
b32 windowDidResize = 0;

typedef struct OSX_GamepadElement {
    IOHIDElementRef elementRef;
    IOHIDElementCookie cookie;
    u32 usagePage, usage;
    s32 min;
    s32 max;
    
    s32 minReport;
    s32 maxReport;
    
    struct OSX_GamepadElement *next;
} OSX_GamepadElement;

typedef struct OSX_GamepadData {
    IOHIDDeviceRef deviceRef;
    
    io_service_t ffservice; // TODO: Force feedback
    
    char product[256];
    u32 usage;
    u32 usagePage;
    
    s32 axes;
    s32 buttons;
    s32 hats;
    s32 elements;
    
    // FIXME: Store the pointer to the virtual gamepad
    
    OSX_GamepadElement *firstAxis;
    OSX_GamepadElement *firstButton;
    OSX_GamepadElement *firstHat;
    
    b32 removed;
    b32 runLoopAttached;
    
    struct OSX_GamepadData *next;
} OSX_GamepadData;

typedef struct {
    u8 down : 1;
    u8 changed : 1;
} ButtonState;

IOHIDManagerRef hidman = NULL;
OSX_GamepadData *gamepads = NULL;

FrameInfo frameInfo = {0};
id window;
id vkLayer;
ButtonState mouseButtons[MouseButtonCount] = {0};

VkResult CreateWindowSurface(VkInstance instance, const VkAllocationCallbacks *allocator, VkSurfaceKHR *surface) {
    vkLayer = objc_msgSend_id(class("CAMetalLayer"), sel("layer"));
    if (!vkLayer) {
        printf("Failed to create layer for view\n");
        return VK_ERROR_EXTENSION_NOT_PRESENT;
    }

    void *colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);

    objc_msgSend_void_id(vkLayer, sel("setColorspace:"), colorSpace);
    objc_msgSend_void_id(vkLayer, sel("setContentsScale:"), objc_msgSend_id(window, sel("backingScaleFactor")));
    id view = objc_msgSend_id(window, sel("contentView"));
    objc_msgSend_void_id(view, sel("setLayer:"), vkLayer);
    objc_msgSend_t(void, BOOL)(view, sel("setWantsLayer:"), YES);

    VkResult err;

    // Assume metal surface

    PFN_vkCreateMetalSurfaceEXT vkCreateMetalSurfaceEXT;
    vkCreateMetalSurfaceEXT = (PFN_vkCreateMetalSurfaceEXT)vkGetInstanceProcAddr(instance, "vkCreateMetalSurfaceEXT");
    if (vkCreateMetalSurfaceEXT) {
        VkMetalSurfaceCreateInfoEXT sci = {
            .sType = VK_STRUCTURE_TYPE_METAL_SURFACE_CREATE_INFO_EXT,
            .pLayer = vkLayer,
        };

        return vkCreateMetalSurfaceEXT(instance, &sci, allocator, surface);
    }

    PFN_vkCreateMacOSSurfaceMVK vkCreateMacOSSurfaceMVK;
    vkCreateMacOSSurfaceMVK = (PFN_vkCreateMacOSSurfaceMVK)vkGetInstanceProcAddr(instance, "vkCreateMacOSSurfaceMVK");

    if (vkCreateMacOSSurfaceMVK) {
        VkMacOSSurfaceCreateInfoMVK createInfo = {
            .sType = VK_STRUCTURE_TYPE_MACOS_SURFACE_CREATE_INFO_MVK,
            .pView = view,
        };
        return vkCreateMacOSSurfaceMVK(instance, &createInfo, allocator, surface);
    }

    return VK_ERROR_EXTENSION_NOT_PRESENT;
}

static void AddHIDElements(CFArrayRef array, OSX_GamepadData *gamepad);

static b32
ElementAlreadyAdded(const IOHIDElementCookie cookie, const OSX_GamepadElement *listitem) {
    while (listitem) {
        if (listitem->cookie == cookie) {
            return true;
        }
        listitem = listitem->next;
    }
    return false;
}

static void
AddHIDElement(const void *value, void *parameter)
{
    OSX_GamepadData *gamepad = (OSX_GamepadData*)parameter;
    IOHIDElementRef refElement = (IOHIDElementRef)value;
    
    const CFTypeID elementTypeID = refElement ? CFGetTypeID(refElement) : 0;
    
    if (refElement && (elementTypeID == IOHIDElementGetTypeID()))
    {
        const IOHIDElementCookie cookie = IOHIDElementGetCookie(refElement);
        const u32 usagePage = IOHIDElementGetUsagePage(refElement);
        const u32 usage = IOHIDElementGetUsage(refElement);
        
        OSX_GamepadElement *element = NULL;
        OSX_GamepadElement **headElement = NULL;
        
        switch (IOHIDElementGetType(refElement))
        {
            case kIOHIDElementTypeInput_Misc: 
            case kIOHIDElementTypeInput_Button:
            case kIOHIDElementTypeInput_Axis: {
                switch (usagePage) {
                    case kHIDPage_GenericDesktop: {
                        switch (usage)
                        {
                            case kHIDUsage_GD_X:
                            case kHIDUsage_GD_Y:
                            case kHIDUsage_GD_Z:
                            case kHIDUsage_GD_Rx:
                            case kHIDUsage_GD_Ry:
                            case kHIDUsage_GD_Rz:
                            case kHIDUsage_GD_Slider:
                            case kHIDUsage_GD_Dial:
                            case kHIDUsage_GD_Wheel: {
                                if (!ElementAlreadyAdded(cookie, gamepad->firstAxis))
                                {
                                    element = malloc(sizeof(*element));
                                    MemorySet(element, sizeof(*element), 0);
                                    if (element)
                                    {
                                        gamepad->axes++;
                                        headElement = &(gamepad->firstAxis);
                                    }
                                }
                            } break;
                            case kHIDUsage_GD_Hatswitch: {
                                if (!ElementAlreadyAdded(cookie, gamepad->firstHat))
                                {
                                    element = malloc(sizeof(*element));
                                    MemorySet(element, sizeof(*element), 0);
                                    if (element)
                                    {
                                        gamepad->hats++;
                                        headElement = &(gamepad->firstHat);
                                    }
                                }
                            } break;
                            case kHIDUsage_GD_DPadUp:
                            case kHIDUsage_GD_DPadDown:
                            case kHIDUsage_GD_DPadRight:
                            case kHIDUsage_GD_DPadLeft:
                            case kHIDUsage_GD_Start:
                            case kHIDUsage_GD_Select:
                            case kHIDUsage_GD_SystemMainMenu: {
                                if (!ElementAlreadyAdded(cookie, gamepad->firstButton))
                                {
                                    element = malloc(sizeof(*element));
                                    MemorySet(element, sizeof(*element), 0);
                                    if (element)
                                    {
                                        gamepad->buttons++;
                                        headElement = &(gamepad->firstButton);
                                    }
                                }
                            } break;
                        }
                    } break;
                    case kHIDPage_Simulation: {
                        switch (usage) {
                            case kHIDUsage_Sim_Rudder:
                            case kHIDUsage_Sim_Throttle:
                            case kHIDUsage_Sim_Accelerator:
                            case kHIDUsage_Sim_Brake: {
                                if (!ElementAlreadyAdded(cookie, gamepad->firstAxis)) {
                                    element = malloc(sizeof(*element));
                                    MemorySet(element, sizeof(*element), 0);
                                    if (element) {
                                        gamepad->axes++;
                                        headElement = &(gamepad->firstAxis);
                                    }
                                }
                            } break;
                        }
                    } break;
                    case kHIDPage_Button:
                    case kHIDPage_Consumer: {
                        if (!ElementAlreadyAdded(cookie, gamepad->firstButton)) {
                            element = malloc(sizeof(*element));
                            MemorySet(element, sizeof(*element), 0);
                            if (element) {
                                gamepad->buttons++;
                                headElement = &(gamepad->firstButton);
                            }
                        }
                    } break;
                }
            } break;
            case kIOHIDElementTypeCollection: {
                CFArrayRef array = IOHIDElementGetChildren(refElement);
                if (array) {
                    AddHIDElements(array, gamepad);
                }
            } break;
            default: break;
        }
        
        if (element && headElement) {
            OSX_GamepadElement *previous = NULL;
            OSX_GamepadElement *current = *headElement;
            
            while (current && usage >= current->usage) {
                previous = current;
                current = current->next;
            }
            
            if (previous) {
                previous->next = element;
            }
            else {
                *headElement = element;
            }
            
            element->elementRef = refElement;
            element->usagePage = usagePage;
            element->usage = usage;
            element->next = current;
            element->minReport = element->min = (s32)IOHIDElementGetLogicalMin(refElement);
            element->maxReport = element->max = (s32)IOHIDElementGetLogicalMax(refElement);
            element->cookie = IOHIDElementGetCookie(refElement);
            
            gamepad->elements++;
        }
    }
}

static void
AddHIDElements(CFArrayRef array, OSX_GamepadData *gamepad)
{
    const CFRange range = { 0, CFArrayGetCount(array) };
    CFArrayApplyFunction(array, range, AddHIDElement, gamepad);
}

static b32
OSX_GetJoystickInfo(IOHIDDeviceRef hidDevice, OSX_GamepadData *gamepad)
{
    CFTypeRef refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDPrimaryUsagePageKey));
    if (refCf)
    {
        CFNumberGetValue(refCf, kCFNumberSInt32Type, &gamepad->usagePage);
    }
    if (gamepad->usagePage != kHIDPage_GenericDesktop) {
        return false;
    }
    
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDPrimaryUsageKey));
    if (refCf)
    {
        CFNumberGetValue(refCf, kCFNumberSInt32Type, &gamepad->usage);
    }
    if (gamepad->usage != kHIDUsage_GD_Joystick && gamepad->usage != kHIDUsage_GD_GamePad && gamepad->usage != kHIDUsage_GD_MultiAxisController)
    {
        return false;
    }
    
    CFRetain(hidDevice);
    
    gamepad->deviceRef = hidDevice;
    
    s32 vendor = 0;
    s32 product = 0;
    s32 version = 0;
    
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDVendorIDKey));
    if (refCf)
    {
        CFNumberGetValue(refCf, kCFNumberSInt32Type, &vendor);
    }
    
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDProductIDKey));
    if (refCf)
    {
        CFNumberGetValue(refCf, kCFNumberSInt32Type, &product);
    }
    
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDVersionNumberKey));
    if (refCf)
    {
        CFNumberGetValue(refCf, kCFNumberSInt32Type, &version);
    }
    
    // TODO: Check for XBOX controllers and use a different way of interacting with them, SDL said so...
    
    char manufacturerString[256];
    char productString[256];
    
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDManufacturerKey));
    if ((!refCf) || (!CFStringGetCString(refCf, manufacturerString, sizeof(manufacturerString), kCFStringEncodingUTF8)))
    {
        manufacturerString[0] = 0;
    }
    refCf = IOHIDDeviceGetProperty(hidDevice, CFSTR(kIOHIDProductKey));
    if ((!refCf) || (!CFStringGetCString(refCf, productString, sizeof(productString), kCFStringEncodingUTF8)))
    {
        productString[0] = 0;
    }
    
    strlcpy(gamepad->product, productString, sizeof(gamepad->product));
    
    CFArrayRef array = IOHIDDeviceCopyMatchingElements(hidDevice, NULL, kIOHIDOptionsTypeNone);
    if (array)
    {
        AddHIDElements(array, gamepad);
        CFRelease(array);
    }
    
    return true;
}

static CFDictionaryRef
OSX_CreateHIDDeviceMatchDictionary(const u32 page, const u32 usage, b32 *okay)
{
    CFDictionaryRef result = NULL;
    CFNumberRef pageNumRef = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &page);
    CFNumberRef usageNumRef = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &usage);
    const void *keys[2] = { (void*)CFSTR(kIOHIDDeviceUsagePageKey), (void*)CFSTR(kIOHIDDeviceUsageKey) };
    const void *vals[2] = { (void*)pageNumRef, (void*)usageNumRef };
    
    if (pageNumRef && usageNumRef)
    {
        result = CFDictionaryCreate(kCFAllocatorDefault, keys, vals, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    }
    
    if (pageNumRef)
    {
        CFRelease(pageNumRef);
    }
    
    if (usageNumRef)
    {
        CFRelease(usageNumRef);
    }
    
    if (!result)
    {
        *okay = false;
    }
    
    return result;
}

static void
OSX_JoystickDeviceWasRemovedCallback(void *ctx, IOReturn result, void *sender) {
    OSX_GamepadData *gamepad = ctx;
    gamepad->removed = true;
    
    if (gamepad->deviceRef) {
        CFRelease(gamepad->deviceRef);
        gamepad->deviceRef = NULL;
    }
}

void
OSX_JoystickDeviceWasAddedCallback(void *ctx, IOReturn res, void *sender, IOHIDDeviceRef ioHIDDeviceObject)
{
    if (res != kIOReturnSuccess) return;
    
    // TODO: Check for duplicates
    
    OSX_GamepadData *gamepad = malloc(sizeof(OSX_GamepadData));
    MemorySet(gamepad, sizeof(*gamepad), 0);
    if (!gamepad) return;
    
    if (!OSX_GetJoystickInfo(ioHIDDeviceObject, gamepad)) {
        // TODO: Free device
        return;
    }
    
    IOHIDDeviceRegisterRemovalCallback(ioHIDDeviceObject, OSX_JoystickDeviceWasRemovedCallback, gamepad);
    IOHIDDeviceScheduleWithRunLoop(ioHIDDeviceObject, CFRunLoopGetCurrent(), GAME_JOYSTICK_RUNLOOP_MODE);
    gamepad->runLoopAttached = true;
    
    //gamepad->instanceID
    //io_service_t ioservice = IOHIDDeviceGetService(ioHIDDeviceObject);
    //if ((ioservice)&&(FFIsForceFeedback(ioservice) == FF_OK)) {
    //gamepad->ffservice = ioservice;
    //}
    
    if (!gamepads) {
        gamepads = gamepad;
    } 
    else {
        OSX_GamepadData *current = gamepads;
        while (current->next) current = current->next;
        
        current->next = gamepad;
    }
    
    printf("Found gamepad: %s\n", gamepad->product);
    printf("\tAxis count: %d\n", gamepad->axes);
    printf("\tButton count: %d\n", gamepad->buttons);
    printf("\tHat count: %d\n", gamepad->hats);
}

void
OSX_ConfigHIDManager(CFArrayRef array)
{
    CFRunLoopRef runLoop = CFRunLoopGetCurrent();
    
    if (IOHIDManagerOpen(hidman, kIOHIDOptionsTypeNone) != kIOReturnSuccess) {
        return;
    }
    
    IOHIDManagerSetDeviceMatchingMultiple(hidman, array);
    IOHIDManagerRegisterDeviceMatchingCallback(hidman, OSX_JoystickDeviceWasAddedCallback, NULL);
    IOHIDManagerScheduleWithRunLoop(hidman, runLoop, GAME_JOYSTICK_RUNLOOP_MODE);
    
    
    while (CFRunLoopRunInMode(GAME_JOYSTICK_RUNLOOP_MODE, 0, TRUE) == kCFRunLoopRunHandledSource)
    {
        // NOP, callback shmoo
    }
}

void
OSX_CreateHIDManager(void)
{
    b32 okay = 1;
    const void *vals[] = {
        (void*) OSX_CreateHIDDeviceMatchDictionary(kHIDPage_GenericDesktop, kHIDUsage_GD_Joystick, &okay),
        (void*) OSX_CreateHIDDeviceMatchDictionary(kHIDPage_GenericDesktop, kHIDUsage_GD_GamePad, &okay),
        (void*) OSX_CreateHIDDeviceMatchDictionary(kHIDPage_GenericDesktop, kHIDUsage_GD_MultiAxisController, &okay),
    };
    
    const size_t numElements = ArrayCount(vals);
    CFArrayRef array = okay ? CFArrayCreate(kCFAllocatorDefault, vals, numElements, &kCFTypeArrayCallBacks) : NULL;
    
    for (int i = 0; i < numElements; ++i)
    {
        if (vals[i])
        {
            CFRelease((CFTypeRef)vals[i]);
        }
    }
    
    if (array)
    {
        hidman = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
        if (hidman)
        {
            OSX_ConfigHIDManager(array);
        }
        CFRelease(array);
    }
}

static b32 GetHIDElementState(OSX_GamepadData *gamepad, OSX_GamepadElement *element, s32 *pValue)
{
    s32 value = 0;
    b32 result = false;
    
    if (gamepad && gamepad->deviceRef && element) {
        IOHIDValueRef valueRef;
        if (IOHIDDeviceGetValue(gamepad->deviceRef, element->elementRef, &valueRef) == kIOReturnSuccess) {
            value = (s32)IOHIDValueGetIntegerValue(valueRef);
            
            if (value < element->minReport) {
                element->minReport = value;
            }
            if (value > element->maxReport) {
                element->maxReport = value;
            }
            *pValue = value;
            
            result = true;
        }
    }
    
    return result;
}

static b32 GetHIDScaledCalibratedState(OSX_GamepadData *gamepad, OSX_GamepadElement *element, s32 min, s32 max, s32 *pValue) {
    const f32 deviceScale = max-min;
    const f32 readScale = element->maxReport-element->minReport;
    b32 result = false;
    if (GetHIDElementState(gamepad, element, pValue)) {
        if (readScale == 0) {
            result = true;
        } else {
            *pValue = (s32)(((*pValue - element->minReport) * deviceScale / readScale) + min);
            result = true;
        }
    }
    
    return result;
}

enum {
    OSX_DUALSENSE_LEFT_JOY_X,
    OSX_DUALSENSE_LEFT_JOY_Y,
    OSX_DUALSENSE_RIGHT_JOY_X,
    OSX_DUALSENSE_LEFT_TRIGGER,
    OSX_DUALSENSE_RIGHT_TRIGGER,
    OSX_DUALSENSE_RIGHT_JOY_Y,
    
    OSX_NEW,
};

enum {
    OSX_DUALSENSE_SQUARE,
    OSX_DUALSENSE_CROSS,
    OSX_DUALSENSE_CIRCLE,
    OSX_DUALSENSE_TRIANGLE,
    OSX_DUALSENSE_LEFT_BUMPER,
    OSX_DUALSENSE_RIGHT_BUMPER,
    OSX_DUALSENSE_LEFT_TRIGGER_D,
    OSX_DUALSENSE_RIGHT_TRIGGER_D,
    OSX_DUALSENSE_START,
    OSX_DUALSENSE_SELECT,
    OSX_DUALSENSE_LEFT_THUMB,
    OSX_DUALSENSE_RIGHT_THUMB,
    OSX_DUALSENSE_PS,
    OSX_DUALSENSE_TOUCH_AREA,
};

void 
OSX_UpdateGamepads(void) 
{
    OSX_GamepadData *current = gamepads;
    usize gamepadIdx = 0;
    
    for (; current; current = current->next, gamepadIdx++) {
        if (current->removed) {
            frameInfo.gamepads[gamepadIdx].available = false;
            continue;
        }
        MemorySet(&frameInfo.gamepads[gamepadIdx], sizeof(Gamepad), 0);
        frameInfo.gamepads[gamepadIdx].available = true;
        
        OSX_GamepadElement *element = current->firstAxis;
        size_t elementIdx = 0;
        for (; element; element = element->next, elementIdx++) {
            s32 value = 0;
            if (!GetHIDScaledCalibratedState(current, element, -32768, 32767, &value)) continue;
            f32 fvalue = (f32)value;
            fvalue /= 32768.f;
            switch (elementIdx) {
                case OSX_DUALSENSE_LEFT_JOY_X: {
                    frameInfo.gamepads[gamepadIdx].leftJoystick.x = fvalue;
                } break;
                case OSX_DUALSENSE_LEFT_JOY_Y: {
                    frameInfo.gamepads[gamepadIdx].leftJoystick.y = -fvalue;
                } break;
                case OSX_DUALSENSE_RIGHT_JOY_X: {
                    frameInfo.gamepads[gamepadIdx].rightJoystick.x = fvalue;
                } break;
                case OSX_DUALSENSE_LEFT_TRIGGER: {
                    frameInfo.gamepads[gamepadIdx].leftTrigger = fvalue;
                } break;
                case OSX_DUALSENSE_RIGHT_TRIGGER: {
                    frameInfo.gamepads[gamepadIdx].rightTrigger = fvalue;
                } break;
                case OSX_DUALSENSE_RIGHT_JOY_Y: {
                    //frameInfo.gamepads[gamepadIdx].rightJoystick.y = -fvalue;
                } break;
                case OSX_NEW: {
                    // TODO: probably the accelerometer
                    //frameInfo.gamepads[gamepadIdx].rightJoystick.y = -fvalue;
                } break;
                default: break;
            }
        }
        
        for (element = current->firstButton, elementIdx = 0; element; element = element->next, elementIdx++) {
            s32 value = 0;
            if (!GetHIDElementState(current, element, &value)) continue;
            switch (elementIdx) {
                case OSX_DUALSENSE_SQUARE: {
                    frameInfo.gamepads[gamepadIdx].h = (value != 0);
                } break;
                case OSX_DUALSENSE_TRIANGLE: {
                    frameInfo.gamepads[gamepadIdx].j = (value != 0);
                } break;
                case OSX_DUALSENSE_CIRCLE: {
                    frameInfo.gamepads[gamepadIdx].k = (value != 0);
                } break;
                case OSX_DUALSENSE_CROSS: {
                    frameInfo.gamepads[gamepadIdx].l = (value != 0);
                } break;
                case OSX_DUALSENSE_LEFT_BUMPER: {
                    frameInfo.gamepads[gamepadIdx].leftBumper = (value != 0);
                } break;
                case OSX_DUALSENSE_RIGHT_BUMPER: {
                    frameInfo.gamepads[gamepadIdx].rightBumper = (value != 0);
                } break;
                case OSX_DUALSENSE_START: {
                    frameInfo.gamepads[gamepadIdx].start = (value != 0);
                } break;
                case OSX_DUALSENSE_SELECT: {
                    frameInfo.gamepads[gamepadIdx].select = (value != 0);
                } break;
                case OSX_DUALSENSE_LEFT_THUMB: {
                    frameInfo.gamepads[gamepadIdx].l3 = (value != 0);
                } break;
                case OSX_DUALSENSE_RIGHT_THUMB: {
                    frameInfo.gamepads[gamepadIdx].r3 = (value != 0);
                } break;
                default: break;
            }
        }
        
        for (element = current->firstHat, elementIdx = 0; element; element = element->next, elementIdx++) {
            s32 value = 0;
            u8 pos = 0;
            if (!GetHIDElementState(current, element, &value)) continue;
            
            s32 range = (element->max - element->min + 1);
            value -= element->min;
            
            if (range == 4) {
                value *= 2;
            } else if (range != 8) {
                value = -1;
            }
            
            switch (value) {
                case 0: {
                    frameInfo.gamepads[gamepadIdx].up = true;
                } break;
                case 1: {
                    frameInfo.gamepads[gamepadIdx].up = true;
                    frameInfo.gamepads[gamepadIdx].right = true;
                } break;
                case 2: {
                    frameInfo.gamepads[gamepadIdx].right = true;
                } break;
                case 3: {
                    frameInfo.gamepads[gamepadIdx].right = true;
                    frameInfo.gamepads[gamepadIdx].down = true;
                } break;
                case 4: {
                    frameInfo.gamepads[gamepadIdx].down = true;
                } break;
                case 5: {
                    frameInfo.gamepads[gamepadIdx].down = true;
                    frameInfo.gamepads[gamepadIdx].left = true;
                } break;
                case 6: {
                    frameInfo.gamepads[gamepadIdx].left = true;
                } break;
                case 7: {
                    frameInfo.gamepads[gamepadIdx].left = true;
                    frameInfo.gamepads[gamepadIdx].up = true;
                } break;
            }
        }
    }
}

void *
OSX_InternalCocoa(id window) 
{
    if (!window) return NULL;
    
    id wdg = objc_msgSend_id(window, sel("delegate"));
    if (!wdg) return NULL;
    
    // TODO: this was something in TIGR that we don't use
    //return wdg
    return NULL;
}

NSSize 
OSX_ContentBackingSize(id window) {
    id contentView = objc_msgSend_id(window, sel("contentView"));
    NSRect rect = objc_msgSend_stret_t(NSRect)(contentView, sel("frame"));
    rect = objc_msgSend_stret_t(NSRect, NSRect)(contentView, sel("convertRectToBacking:"), rect);
    
    return rect.size;
}

NSUInteger 
OSX_ApplicationShouldTerminate(id self, SEL sel, id sender) 
{
    shouldTerminate = true;
    return 0;
}

void 
OSX_WindowWillClose(id self, SEL sel, id notification) 
{
    NSUInteger value = 1;
    object_setInstanceVariable(self, "closed", (void*)value);
    shouldTerminate = true;
}

void 
OSX_WindowDidEnterFullscreen(id self, SEL sel, id notification)
{
    windowDidResize = 1;
}

void
OSX_WindowDidBecomeKey(id self, SEL sel, id notification) 
{
    // TODO
}

void
OSX_MouseEntered(id self, SEL sel, id notification) 
{
    // TODO
}

void 
OSX_MouseExited(id self, SEL sel, id notification) 
{
    // TODO
}

b32 
OSX_IsWindowClosed(id window) 
{
    id wdg = objc_msgSend_id(window, sel("delegate"));
    if (!wdg) return false;
    NSUInteger value = 0;
    object_getInstanceVariable(wdg, "closed", (void**)&value);
    return value ? true : false;
}

b32
OSX_IsWindowVisible(id window)
{
    id wdg = objc_msgSend_id(window, sel("delegate"));
    if (!wdg) return false;
    NSUInteger value = 0;
    object_getInstanceVariable(wdg, "visible", (void**)&value);
    return value ? true : false;
}

id
OSX_PushPool(void)
{
    id pool = objc_msgSend_id(class("NSAutoreleasePool"), sel("alloc"));
    return objc_msgSend_id(pool, sel("init"));
}

void
OSX_PopPool(id pool)
{
    objc_msgSend_id(pool, sel("drain"));
}

static KeyboardKey OSX_ConvertKeyCode(u16 keycode) {
    switch (keycode) {
        case kVK_ANSI_A: return KeyA;
        case kVK_ANSI_B: return KeyB;
        case kVK_ANSI_C: return KeyC;
        case kVK_ANSI_D: return KeyD;
        case kVK_ANSI_E: return KeyE;
        case kVK_ANSI_F: return KeyF;
        case kVK_ANSI_G: return KeyG;
        case kVK_ANSI_H: return KeyH;
        case kVK_ANSI_I: return KeyI;
        case kVK_ANSI_J: return KeyJ;
        case kVK_ANSI_K: return KeyK;
        case kVK_ANSI_L: return KeyL;
        case kVK_ANSI_M: return KeyM;
        case kVK_ANSI_N: return KeyN;
        case kVK_ANSI_O: return KeyO;
        case kVK_ANSI_P: return KeyP;
        case kVK_ANSI_Q: return KeyQ;
        case kVK_ANSI_R: return KeyR;
        case kVK_ANSI_S: return KeyS;
        case kVK_ANSI_T: return KeyT;
        case kVK_ANSI_U: return KeyU;
        case kVK_ANSI_V: return KeyV;
        case kVK_ANSI_W: return KeyW;
        case kVK_ANSI_X: return KeyX;
        case kVK_ANSI_Y: return KeyY;
        case kVK_ANSI_Z: return KeyZ;
        case kVK_Space: return KeySpace;
        
        case kVK_Escape: return KeyEscape;
        case kVK_Delete: return KeyBackspace;
        case kVK_ForwardDelete: return KeyDelete;
        case kVK_LeftArrow: return KeyLeft;
        case kVK_RightArrow: return KeyRight;
        case kVK_UpArrow: return KeyUp;
        case kVK_DownArrow: return KeyDown;
        case kVK_Return: return KeyEnter;
        default: return KeyUnknown;
    }
}

Arena eventArena = {0};
KeyEvent *firstKeyEvent = NULL, *lastKeyEvent = NULL;

typedef struct {
    b32 changed;
    b32 down;
} KeyState;

KeyState keyboardKeys[KeyCount] = {0};

void
OSX_HandleEvents(id window, id event)
{
    if (!event) return;
    
    NSUInteger type = objc_msgSend_t(NSUInteger)(event, sel("type"));
    switch (type)
    {
        case 1: {// Left mouse down
            mouseButtons[MouseButtonLeft].changed = true;
            mouseButtons[MouseButtonLeft].down = true;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 2: {// Left mouse up
            mouseButtons[MouseButtonLeft].changed = true;
            mouseButtons[MouseButtonLeft].down = false;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 3: {// Right mouse down
            mouseButtons[MouseButtonRight].changed = true;
            mouseButtons[MouseButtonRight].down = true;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 4: {// Right mouse up
            mouseButtons[MouseButtonRight].changed = true;
            mouseButtons[MouseButtonRight].down = false;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 25: {// Other mouse down
            mouseButtons[MouseButtonMiddle].changed = true;
            mouseButtons[MouseButtonMiddle].down = true;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 26: {// Other mouse up
            mouseButtons[MouseButtonMiddle].changed = true;
            mouseButtons[MouseButtonMiddle].down = false;
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
        case 12: { // Modifiers
            NSUInteger mods = objc_msgSend_t(NSUInteger)(event, sel("modifierFlags"));
        } break;
        case 10: { // Key down
            u16 keyCode = objc_msgSend_t(u16)(event, sel("keyCode"));
            KeyboardKey key = OSX_ConvertKeyCode(keyCode);
//            if (key == KeyUnknown) goto exitWithPass;
            id chars = objc_msgSend_t(id)(event, sel("characters"));

            u8 *zstr = objc_msgSend_t(u8 *)(chars, sel("UTF8String"));

            KeyEvent *event = ArenaAlloc(&eventArena, sizeof(*event));

            if (!zstr) event->codepoint = 0;
            else event->codepoint = zstr[0];
            if (key == KeyEnter) event->codepoint = '\n';
            event->key = key;
            event->pressed = true;
            event->valid = true;

            DLLPushBack(firstKeyEvent, lastKeyEvent, event);

            keyboardKeys[key].changed = true;
            keyboardKeys[key].down = true;
        } break;
        case 11: { // Key up
            u16 keyCode = objc_msgSend_t(u16)(event, sel("keyCode"));
            KeyboardKey key = OSX_ConvertKeyCode(keyCode);
//            if (key == KeyUnknown) goto exitWithPass;
            id chars = objc_msgSend_t(id)(event, sel("characters"));

            u8 *zstr = objc_msgSend_t(u8 *)(chars, sel("UTF8String"));

            KeyEvent *event = ArenaAlloc(&eventArena, sizeof(*event));

            if (!zstr) event->codepoint = 0;
            else event->codepoint = zstr[0];
            if (key == KeyEnter) event->codepoint = '\n';
            event->key = key;
            event->pressed = false;
            event->valid = true;

            DLLPushBack(firstKeyEvent, lastKeyEvent, event);

            keyboardKeys[key].changed = true;
            keyboardKeys[key].down = false;
        } break;
        default: {
exitWithPass:
            objc_msgSend_void_id(NSApp, sel("sendEvent:"), event);
        } break;
    }
}

b32 osx_initialized = false;

void OSX_WindowDidResize(id self, SEL sel, id notification) {
    if (!osx_initialized) return;

    NSSize s = OSX_ContentBackingSize(window);
    frameInfo.resolution = (Vector2){s.width, s.height};
    GameUpdateAndRender(&frameInfo);
}

int main(int argc, char **argv) {
    ArenaInit(&scratchSpace, SCRATCH_SPACE_SIZE);
    ArenaInit(&eventArena, KB(16));

    id autoreleasePool = OSX_PushPool();
    
    objc_msgSend_id(class("NSApplication"), sel("sharedApplication"));
    objc_msgSend_t(void, NSInteger)(NSApp, sel("setActivationPolicy:"), NSApplicationActivationPolicyRegular);
    
    Class appDelegateClass = makeClass("AppDelegate", "NSObject");
    addMethod(appDelegateClass, "applicationShouldTerminate", OSX_ApplicationShouldTerminate, NSUIntegerEncoding"@:@");
    id dgAlloc = objc_msgSend_id((id)appDelegateClass, sel("alloc"));
    id dg = objc_msgSend_id(dgAlloc, sel("init"));
    
    objc_msgSend_void_id(NSApp, sel("setDelegate:"), dg);
    objc_msgSend_void(NSApp, sel("finishLaunching"));
    
    id menuBar = objc_alloc("NSMenu");
    menuBar = objc_msgSend_id(menuBar, sel("init"));
    
    id appMenuItem = objc_alloc("NSMenuItem");
    appMenuItem = objc_msgSend_id(appMenuItem, sel("init"));
    
    objc_msgSend_void_id(menuBar, sel("addItem:"), appMenuItem);
    objc_msgSend_t(id, id)(NSApp, sel("setMainMenu:"), menuBar);
    
    id processInfo = objc_msgSend_id(class("NSProcessInfo"), sel("processInfo"));
    id appName = objc_msgSend_id(processInfo, sel("processName"));
    
    id appMenu = objc_alloc("NSMenu");
    appMenu = objc_msgSend_t(id, id)(appMenu, sel("initWithTitle:"), appName);
    
    id quitTitlePrefixString = objc_msgSend_t(id, const char *)(class("NSString"), sel("stringWithUTF8String:"), "Quit ");
    id quitTitle = objc_msgSend_t(id, id)(quitTitlePrefixString, sel("stringByAppendingString:"), appName);
    
    id quitMenuItemKey = objc_msgSend_t(id, const char *)(class("NSString"), sel("stringWithUTF8String:"), "q");
    id quitMenuItem = objc_alloc("NSMenuItem");
    quitMenuItem = objc_msgSend_t(id, id, SEL, id)(quitMenuItem, sel("initWithTitle:action:keyEquivalent:"), quitTitle, sel("terminate:"), quitMenuItemKey);
    
    objc_msgSend_void_id(appMenu, sel("addItem:"), quitMenuItem);
    objc_msgSend_void_id(appMenuItem, sel("setSubmenu:"), appMenu);
    
    
    NSUInteger windowStyleMask = NSWindowStyleRegular & ~NSWindowStyleMaskMiniaturizable;
    int windowScale = 1;
    
    NSRect rect = {{0,0},{800*windowScale, 600*windowScale}};
    id windowAlloc = objc_msgSend_id(class("NSWindow"), sel("alloc"));
    window = objc_msgSend_t(id, NSRect, NSUInteger, NSUInteger, BOOL)(windowAlloc, sel("initWithContentRect:styleMask:backing:defer:"), rect, windowStyleMask, 2, NO);
    
    objc_msgSend_void_bool(window, sel("setReleasedWhenClosed:"), NO);
    
    Class windowDelegateClass = objc_allocateClassPair((Class)objc_getClass("NSObject"), "WindowDelegate", 0);
    addIvar(windowDelegateClass, "closed", sizeof(NSUInteger), NSUIntegerEncoding);
    addIvar(windowDelegateClass, "visible", sizeof(NSUInteger), NSUIntegerEncoding);
    addMethod(windowDelegateClass, "windowWillClose:", OSX_WindowWillClose, "v@:@");
    addMethod(windowDelegateClass, "windowDidEnterFullscreen:", OSX_WindowDidEnterFullscreen, "v@:@");
    addMethod(windowDelegateClass, "windowDidResize:", OSX_WindowDidResize, "v@:@");
    addMethod(windowDelegateClass, "mouseEntered:", OSX_MouseEntered, "v@:@");
    addMethod(windowDelegateClass, "mouseExited:", OSX_MouseExited, "v@:@");
    
    id wdgAlloc = objc_msgSend_id((id)windowDelegateClass, sel("alloc"));
    id wdg = objc_msgSend_id(wdgAlloc, sel("init"));
    
    b32 fullscreen = false;
    if (fullscreen)
    {
        objc_msgSend_void_id(window, sel("toggleFullscreen:"), window);
    }
    else
    {
        NSUInteger value = true;
        object_setInstanceVariable(wdg, "visible", (void*)value);
    }
    
    objc_msgSend_void_id(window, sel("setDelegate:"), wdg);

    RendererBegin();

    id contentView = objc_msgSend_id(window, sel("contentView"));

    objc_msgSend_void_id(window, sel("makeKeyAndOrderFront:"), window);
    objc_msgSend_void_bool(window, sel("setAcceptsMouseMovedEvents:"), YES);

    id blackColor = objc_msgSend_id(class("NSColor"), sel("blackColor"));
    objc_msgSend_void_id(window, sel("setBackgroundColor:"), blackColor);

    objc_msgSend_void_bool(NSApp, sel("activateIgnoringOtherApps:"), YES);

    NSSize windowContentSize = OSX_ContentBackingSize(window);
    
    {
        int trackingFlags = NSTrackingMouseEnteredAndExited | NSTrackingActiveInKeyWindow | NSTrackingInVisibleRect;
        id trackingArea = objc_msgSend_id(class("NSTrackingArea"), sel("alloc"));
        trackingArea = objc_msgSend_t(id, NSRect, int, id, id)(trackingArea, sel("initWithRect:options:owner:userInfo:"), rect, trackingFlags, wdg, 0);
        objc_msgSend_void_id(contentView, sel("addTrackingArea:"), trackingArea);
    }

    u64 prevTimestamp = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    u64 startTime = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
    u64 deltaTimeNs = 0;
    
    OSX_CreateHIDManager();

    NSSize s = OSX_ContentBackingSize(window);
    frameInfo.resolution = (Vector2){s.width, s.height};

    GameInit();

    osx_initialized = true;
    
    while (!shouldTerminate) {
        OSX_PopPool(autoreleasePool);
        autoreleasePool = OSX_PushPool();
        
        id keyWindow = objc_msgSend_id(NSApp, sel("keyWindow"));
        usize eventMask = NSAllEventMask;
        
        if (keyWindow == window)
        {
            
        }
        else
        {
            eventMask &= ~(NSKeyDownMask | NSKeyUpMask);
        }
        
        id event = 0;
        BOOL visible = false;
        s32 maxEventsPerFrame = 256;
        
        do {
            event = objc_msgSend_t(id, NSUInteger, id, id, BOOL)(NSApp, sel("nextEventMatchingMask:untilDate:inMode:dequeue:"), eventMask, nil, NSDefaultRunLoopMode, YES);
            if (event != 0)
            {
                OSX_HandleEvents(window, event);
            }
            else
            {
                visible = OSX_IsWindowVisible(window);
            }
            maxEventsPerFrame--;
        } while (event != 0 || !visible && maxEventsPerFrame > 0);
        
        objc_msgSend_void(NSApp, sel("updateWindows"));
        
        OSX_UpdateGamepads();

        NSSize s = OSX_ContentBackingSize(window);
        frameInfo.resolution = (Vector2){s.width, s.height};

        { // The game side of stuff
            GameUpdateAndRender(&frameInfo);
        }

        for (int i = 0; i < ArrayCount(mouseButtons); ++i) {
            mouseButtons[i].changed = false;
        }

        for (usize i = 0; i < ArrayCount(keyboardKeys); ++i) {
            keyboardKeys[i].changed = false;
        }

        ArenaReset(&eventArena);
        firstKeyEvent = NULL;
        lastKeyEvent = NULL;
        
        u64 frameEnd = clock_gettime_nsec_np(CLOCK_UPTIME_RAW);
        deltaTimeNs = frameEnd - prevTimestamp;
        prevTimestamp = frameEnd;
        frameInfo.currentTimeNs = prevTimestamp-startTime;
        frameInfo.deltaTime = (f32)deltaTimeNs / 1e9f;
    }
    
    if (!OSX_IsWindowClosed(window) && !shouldTerminate) {
        objc_msgSend_void(window, sel("close"));
    }
    
    // Potentially unhide the cursor

    RendererEnd();

    objc_msgSend_void(wdg, sel("release"));
//    objc_msgSend_void(openglContext, sel("release"));
    objc_msgSend_void(window, sel("release"));
}

u8 *LoadFile(Arena *arena, const char *path, usize *size) {
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;

    fseek(file, 0, SEEK_END);
    usize fileSize = ftell(file);
    rewind(file);

    u8 *fileContents = ArenaAlloc(arena, fileSize);
    if (!fileContents) {
        fclose(file);
        return NULL;
    }

    fread(fileContents, 1, fileSize, file);
    fclose(file);

    if (size) *size = fileSize;
    return fileContents;
}

void GetFramebufferSize(u32 *width, u32 *height) {
    NSSize size = OSX_ContentBackingSize(window);

    *width = size.width;
    *height = size.height;
}

void DebugBreak(void) {
    raise(SIGTRAP);
}

usize GetPageSize(void) {
    return getpagesize();
}

void *MemoryReserve(usize size) {
    void *result = mmap(NULL, size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (result == MAP_FAILED) {
        return NULL;
    }
    return result;
}

void  MemoryCommit(void *ptr, usize size) {
    mprotect(ptr, size, PROT_READ|PROT_WRITE);
    madvise(ptr, size, MADV_WILLNEED);
}

void  MemoryDecommit(void *ptr, usize size) {
    madvise(ptr, size, MADV_DONTNEED);
    mprotect(ptr, size, PROT_NONE);
}

void  MemoryRelease(void *ptr, usize size) {
    munmap(ptr, size);
}

//STUB
b32 DidFramebufferResize(void) {
    return false;
}

Vector2 GetMousePosition(void) {
    NSPoint p = objc_msgSend_t(NSPoint)(window, sel("mouseLocationOutsideOfEventStream")); 
     
    id view = objc_msgSend_id(window, sel("contentView")); 
    NSRect adjustFrame = objc_msgSend_stret_t(NSRect)(view, sel("frame")); 
     
    // WARNING: Untested!!! 
    p.x = Clamp(0, p.x, adjustFrame.size.width); 
    p.y = Clamp(0, p.y, adjustFrame.size.height); 
     
    NSRect r = { p, { 0, 0 }}; 
    r = objc_msgSend_stret_t(NSRect, NSRect)(view, sel("convertRectToBacking:"), r); 
    p = r.origin; 
     
    u32 width, height;
    GetFramebufferSize(&width, &height);
     
    return (Vector2){p.x, (f32)height-p.y};
}

b32 IsMouseButtonPressed(MouseButton button) {
    return mouseButtons[button].changed && mouseButtons[button].down;
}

b32 IsMouseButtonReleased(MouseButton button) {
    return mouseButtons[button].changed && !mouseButtons[button].down;
}

b32 IsMouseButtonDown(MouseButton button) {
    return mouseButtons[button].down;
}

b32 IsMouseButtonUp(MouseButton button) {
    return !mouseButtons[button].down;
}

KeyEvent GetKeyEvent() {
    if (!firstKeyEvent) return (KeyEvent){0};

    KeyEvent ev = {
        .key = firstKeyEvent->key,
        .pressed = firstKeyEvent->pressed,
        .codepoint = firstKeyEvent->codepoint,
        .valid = firstKeyEvent->valid,
    };

    DLLRemove(firstKeyEvent, lastKeyEvent, firstKeyEvent);

    return ev;
}

b32 IsKeyPressed(KeyboardKey key) {
    return keyboardKeys[key].changed && keyboardKeys[key].down;
}

b32 IsKeyReleased(KeyboardKey key) {
    return keyboardKeys[key].changed && !keyboardKeys[key].down;
}

b32 IsKeyUp(KeyboardKey key) {
    return !keyboardKeys[key].down;
}

b32 IsKeyDown(KeyboardKey key) {
    return keyboardKeys[key].down;
}

FrameInfo *GetFrameInfo(void) {
    return &frameInfo;
}
