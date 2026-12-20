#ifndef __MYSPI_H
#define __MYSPI_H

void myspi_Init (void);
void myspi_start (void);
void myspi_stop (void);
uint8_t myspi_exchange (uint8_t bytesend);

#endif
