/*
 * NRF24L01.c
 *
 *  Created on: May 28, 2024
 *      Author: Admin
 */

#include "stm32f1xx_hal.h"
#include "NRF24L01.h"

extern SPI_HandleTypeDef hspi1;
#define NRF24_SPI &hspi1

//Define select chip pin and enable chip pin
#define NRF24_CE_PORT	GPIOB
#define NRF24_CE_Pin	GPIO_PIN_0

#define NRF24_CSN_PORT	GPIOA
#define NRF24_CSN_Pin	GPIO_PIN_4

//Select Slave device
void CS_Select (void)
{
	HAL_GPIO_WritePin(NRF24_CSN_PORT, NRF24_CSN_Pin, GPIO_PIN_RESET);
}

//UnSelect device
void CS_UnSelect (void)
{
	HAL_GPIO_WritePin(NRF24_CSN_PORT, NRF24_CSN_Pin, GPIO_PIN_SET);
}

// Enable the device
void CE_Enable (void)
{
	HAL_GPIO_WritePin(NRF24_CE_PORT, NRF24_CE_Pin, GPIO_PIN_SET);
}
//Disable the device
void CE_Disable (void)
{
	HAL_GPIO_WritePin(NRF24_CE_PORT, NRF24_CE_Pin, GPIO_PIN_RESET);
}

//This function will write data into the specific resiter
// Its paramester is registers where you want to write data and that data

// Write a single byte to the particular register
void nrf24_WriteReg (uint8_t Reg, uint8_t Data)
{
	uint8_t buf[2];
	buf[0] = Reg|1<<5;
	buf[1] = Data;

	//Pull the CS Pin LOW to select the device
	CS_Select();

	HAL_SPI_Transmit(NRF24_SPI, buf, 2, 1000);

	//Pull the CS HIGH to release the device
	CS_UnSelect();
}

//Write multiple bytes starting from a particular register

void nrf24_WriteRegMulti (uint8_t Reg, uint8_t *data, int size)
{
	uint8_t buf[2];
	buf[0] = Reg|1<<5;
	//buf[1] = Data;

	//Pull the CS Pin LOW to select the device
	CS_Select();

	HAL_SPI_Transmit(NRF24_SPI, buf, 1, 100);
	HAL_SPI_Transmit(NRF24_SPI, data, size, 1000);

	//Pull the CS HIGH to releasethe device
	CS_UnSelect();
}

// This function will return the data which we read from the register
uint8_t nrf24_ReadReg (uint8_t Reg)
{
	uint8_t data = 0;

	//Pull the CS Pin LOW to select the device
	CS_Select();

	HAL_SPI_Transmit(NRF24_SPI, &Reg, 1, 100);
	HAL_SPI_Receive(NRF24_SPI, &data, 1, 100);

	//Pull the CS HIGH to releasethe device
	CS_UnSelect();

	return data;
}

/*
 * Read multiple bytes from the register
 * Doc nhieu byte du lieu bat dau tu con tro thanh ghi den bien ma ban muon luu tru du lieu
 * Size la so byte muon doc
 * */
void nrf24_ReadReg_Multi (uint8_t Reg, uint8_t *data, int size)
{
	//Pull the CS Pin LOW to select the device
	CS_Select();

	HAL_SPI_Transmit(NRF24_SPI, &Reg, 1, 100);
	HAL_SPI_Receive(NRF24_SPI, data, size, 1000);

	//Pull the CS HIGH to release the device
	CS_UnSelect();
}

// This function will send special command to the NRF
void nrfsendCmd (uint8_t cmd)
{
	//Pull the CS Pin LOW to select the device
	CS_Select();

	HAL_SPI_Transmit(NRF24_SPI, &cmd, 1, 100);

	//Pull the CS HIGH to releasethe device
	CS_UnSelect();
}

// Cấu hình, khởi tạo NRF24L01
void NRF24_Init (void)
{
	// disable the chip before configuring the device
	CE_Disable();

	nrf24_WriteReg(CONFIG, 0);  //will be configured later

	nrf24_WriteReg(EN_AA, 0);	// No Auto ACK

	nrf24_WriteReg(EN_RXADDR, 0);	//Not Enabling any data pipe right now

	nrf24_WriteReg(SETUP_AW, 0X03);	// 5 bytes for the TX/RX address

	nrf24_WriteReg (SETUP_RETR, 0);	// No retransmission

	nrf24_WriteReg(RF_CH, 0);	//will be setup during Tx or Rx

	nrf24_WriteReg(RF_SETUP, 0x0E);	//power = 0db, data rate = 2Mbps

	// Enable the chip before configuring the device
	CE_Enable();
}

// set up the Tx Mode
//Tham so la dia chi cua ong thu va so kenh

void NRF24_TxMode (uint8_t *Address, uint8_t channel)
{
	// disable the chip before configuring the device
	CE_Disable();

	nrf24_WriteReg(RF_CH, channel);		//Select the channel

	nrf24_WriteRegMulti(TX_ADDR, Address, 5);	//write the TX address

	//power up the device
	uint8_t config = nrf24_ReadReg(CONFIG);
	config = config | (1 << 1);
	nrf24_WriteReg(CONFIG, config);

	//Enable the chip after configuring the device
	CE_Enable();
}

// Gửi dữ liệu đi bằng nRF24L01
uint8_t NRF24_Transmit (uint8_t *data)
{
	uint8_t cmdtosend = 0;

	//select the device
	CS_Select();

	//payload command
	cmdtosend = W_TX_PAYLOAD;
	HAL_SPI_Transmit(NRF24_SPI, &cmdtosend, 1, 100);

	// send the payload
	HAL_SPI_Transmit(NRF24_SPI, data, 32, 1000);

	//UnSelect the device
	CS_UnSelect();

	HAL_Delay(1);

	//Make sure transmit data completely
	uint8_t fifostatus = nrf24_ReadReg(FIFO_STATUS);

	if ((fifostatus&(1<<4)) && (!(fifostatus&(1<<3))))
		{
			cmdtosend = FLUSH_TX;
			nrfsendCmd(cmdtosend);

			return 1;
		}
	return 0;
}

void NRF24_RxMode (uint8_t *Address, uint8_t channel)
{
	// disable the chip before configuring the device
	CE_Disable();

	nrf24_WriteReg(RF_CH, channel);		//Select the channel

	//Select data pipe 1
	uint8_t en_rxaddr = nrf24_ReadReg(EN_RXADDR);
	en_rxaddr = en_rxaddr | (1 << 1);
	nrf24_WriteReg (EN_RXADDR, en_rxaddr);

	nrf24_WriteRegMulti(RX_ADDR_P1, Address, 5);	//write the TX address

	nrf24_WriteReg(RX_PW_P1, 32);	//32 bit payload size for pipe 1

	//power up the device
	uint8_t config = nrf24_ReadReg(CONFIG);
	config = config | (1 << 1) | (1<<0);
	nrf24_WriteReg(CONFIG, config);

	//Enable the chip after configuring the device
	CE_Enable();
}
// Kiểm tra xem có dữ liệu ở một ống nào không
uint8_t isDataAvailable (int pipenum)
{
	uint8_t status = nrf24_ReadReg(STATUS);

	if ((status&(1<<6))&&(status&(pipenum<<1)))
	{
		nrf24_WriteReg(STATUS, (1<<6));

		return 1;
	}

	return 0;
}
// Hàm nhận dữ liệu gửi từ nRF24L01
void NRF24_Receive (uint8_t *data)
{
	uint8_t cmdtosend = 0;

	//select the device
	CS_Select();

	//payload command
	cmdtosend = R_RX_PAYLOAD;
	HAL_SPI_Transmit(NRF24_SPI, &cmdtosend, 1, 100);

	// send the payload
	HAL_SPI_Receive(NRF24_SPI, data, 32, 1000);

	//UnSelect the device
	CS_UnSelect();

	HAL_Delay(1);

	cmdtosend = FLUSH_RX;
	nrfsendCmd(cmdtosend);
}
