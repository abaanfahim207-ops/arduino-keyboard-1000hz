/*
  Copyright 2010  Dean Camera (dean [at] fourwalledcubicle [dot] com)
  Copyright 2011  Darran Hunt (darran [at] hunt dot net dot nz)

  Main source file for the Arduino-keyboard project v0.3.
*/

#include "Arduino-keyboard.h"

uint8_t PrevKeyboardHIDReportBuffer[sizeof(USB_KeyboardReport_Data_t)];

USB_ClassInfo_HID_Device_t Keyboard_HID_Interface =
	{
		.Config =
			{
				.InterfaceNumber           = 0,
				.ReportINEndpointNumber    = KEYBOARD_EPNUM,
				.ReportINEndpointSize      = KEYBOARD_EPSIZE,
				.ReportINEndpointDoubleBank= false,
				.PrevReportINBuffer        = PrevKeyboardHIDReportBuffer,
				.PrevReportINBufferSize    = sizeof(PrevKeyboardHIDReportBuffer),
			},
	};

RingBuff_t USARTtoUSB_Buffer;
uint8_t keyboardData[8] = { 0 };
uint8_t ledReport = 0;

int main(void)
{
	SetupHardware();
	RingBuffer_InitBuffer(&USARTtoUSB_Buffer);
	sei();

	for (;;)
	{
		HID_Device_USBTask(&Keyboard_HID_Interface);
		USB_USBTask();
	}
}

void SetupHardware(void)
{
	MCUSR &= ~(1 << WDRF);
	wdt_disable();

	USB_Init();

	TCCR0B = (1 << CS02);
	
	AVR_RESET_LINE_PORT |= AVR_RESET_LINE_MASK;
	AVR_RESET_LINE_DDR  |= AVR_RESET_LINE_MASK;

	UCSR1B = 0;
	UCSR1A = 0;
	UCSR1C = 0;

	// ORIGINAL WAS: SERIAL_2X_UBBRVAL(9600)
	// MODIFIED FOR HIGH-SPEED SERIAL:
	UBRR1  = SERIAL_2X_UBBRVAL(115200);

	UCSR1C = ((1 << UCSZ11) | (1 << UCSZ10));
	UCSR1A = (1 << U2X1);
	UCSR1B = ((1 << RXCIE1) | (1 << TXEN1) | (1 << RXEN1));

	LEDs_Init();
}

void EVENT_USB_Device_Connect(void) {}
void EVENT_USB_Device_Disconnect(void) {}

void EVENT_USB_Device_ConfigurationChanged(void)
{
	HID_Device_ConfigureEndpoints(&Keyboard_HID_Interface);
	USB_Device_EnableSOFEvents();
}

void EVENT_USB_Device_UnhandledControlRequest(void)
{
	HID_Device_ProcessControlRequest(&Keyboard_HID_Interface);
}

void EVENT_USB_Device_StartOfFrame(void)
{
	HID_Device_MillisecondElapsed(&Keyboard_HID_Interface);
}

bool CALLBACK_HID_Device_CreateHIDReport(
    USB_ClassInfo_HID_Device_t* const HIDInterfaceInfo,
    uint8_t* const ReportID,
    const uint8_t ReportType,
    void* ReportData,
    uint16_t* const ReportSize)
{
	uint8_t *datap = ReportData;
	int ind;

	RingBuff_Count_t BufferCount = RingBuffer_GetCount(&USARTtoUSB_Buffer);

	if (BufferCount >= 8) {
		for (ind = 0; ind < 8; ind++) {
			keyboardData[ind] = RingBuffer_Remove(&USARTtoUSB_Buffer);
		}
		Serial_TxByte(ledReport);
	}

	for (ind = 0; ind < 8; ind++) {
		datap[ind] = keyboardData[ind];
	}

	*ReportSize = sizeof(USB_KeyboardReport_Data_t);
	return false;
}

void CALLBACK_HID_Device_ProcessHIDReport(USB_ClassInfo_HID_Device_t* const HIDInterfaceInfo,
                                          const uint8_t ReportID,
                                          const uint8_t ReportType,
                                          const void* ReportData,
                                          const uint16_t ReportSize)
{
	ledReport = *((uint8_t *)ReportData);
}

ISR(USART1_RX_vect, ISR_BLOCK)
{
	uint8_t ReceivedByte = UDR1;

	if (USB_DeviceState == DEVICE_STATE_Configured)
		RingBuffer_Insert(&USARTtoUSB_Buffer, ReceivedByte);
}