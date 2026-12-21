/**
 * @file furi_hal_serial.h
 *
 * USB CDC (Communications Device Class, i.e. virtual COM port) HAL API
 * 
 * Furi Core does NOT depend on this abstraction layer. If the target supports
 * USB CDC, it must define an implementation in
 * `targets/fXXX/furi_hal/furi_hal_usb_cdc.c`.
 * 
 * Additionally, it the target supports USB CDC, it must define
 * `targets/fXXX/config/furi_hal_config.h` with a macro named
 * `FURI_HAL_USB_CDC_AVAILABLE`.
 */
#pragma once

#include <furi_hal_config.h>

#ifdef FURI_HAL_USB_CDC_AVAILABLE

#include <furi.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FuriHalUsbCdcStopBits_1,
    FuriHalUsbCdcStopBits_1_5,
    FuriHalUsbCdcStopBits_2,
    FuriHalUsbCdcStopBitsMAX,
} FuriHalUsbCdcStopBits;

typedef enum {
    FuriHalUsbCdcParityNone,
    FuriHalUsbCdcParityOdd,
    FuriHalUsbCdcParityEven,
    FuriHalUsbCdcParityMark,
    FuriHalUsbCdcParitySpace,
    FuriHalUsbCdcParityMAX,
} FuriHalUsbCdcParity;

typedef enum {
    FuriHalUsbCdcDataBits_5,
    FuriHalUsbCdcDataBits_6,
    FuriHalUsbCdcDataBits_7,
    FuriHalUsbCdcDataBits_8,
    FuriHalUsbCdcDataBits_16,
    FuriHalUsbCdcDataBitsMAX,
} FuriHalUsbCdcDataBits;

typedef struct {
    uint32_t baud_rate;
    FuriHalUsbCdcStopBits stop_bis;
    FuriHalUsbCdcParity parity;
    FuriHalUsbCdcDataBits data_bits;
} FuriHalUsbCdcConfig;

typedef enum {
    FuriHalUsbCdcCtrlLineDtr = 1 << 0,
    FuriHalUsbCdcCtrlLineRts = 1 << 1,
    FuriHalUsbCdcCtrlLineMAX,
} FuriHalUsbCdcCtrlLine;

typedef struct {
    void (*tx_ep_callback)(void* context);
    void (*rx_ep_callback)(void* context);
    void (*state_callback)(void* context, bool is_connected);
    void (*ctrl_line_callback)(void* context, FuriHalUsbCdcCtrlLine state);
    void (*config_callback)(void* context, const FuriHalUsbCdcConfig* config);
} FuriHalUsbCdcCallbacks;

/**
 * @brief Initializes and enables USB CDC
 */
void furi_hal_usb_cdc_init(void);

/**
 * @brief Disabled and deinitializes USB CDC
 */
void furi_hal_usb_cdc_deinit(void);

/**
 * @brief Sets callback functions for the USB CDC interface
 */
void furi_hal_usb_cdc_set_callbacks(uint8_t if_num, const FuriHalUsbCdcCallbacks* cb, void* context);

/**
 * @brief Sends data via USB CDC
 * 
 * @param[in] if_num Number of the interface
 * @param[in] buf Buffer to read data from
 * @param[in] len Number of bytes to send
 */
void furi_hal_usb_cdc_send(uint8_t if_num, const uint8_t* buf, size_t len);

/**
 * @brief Receives data via USB CDC
 * 
 * @param[in] if_num Number of the interface
 * @param[in] buf Buffer to read data into
 * @param[in] max_len Maximum number of bytes to read
 * 
 * @return Number of received bytes
 */
size_t furi_hal_usb_cdc_receive(uint8_t if_num, uint8_t* buf, size_t max_len);

#ifdef __cplusplus
}
#endif

#else
#error "This target does not support USB CDC, but someone included this header"
#endif // FURI_HAL_USB_CDC_AVAILABLE
