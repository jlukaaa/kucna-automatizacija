#ifndef APP_H
#define APP_H

/* Poziva se jednom iz main.c (USER CODE 2), poslije inicijalizacije periferija. */
void app_init(void);

/* Poziva se u svakom prolazu glavne petlje (USER CODE 3). */
void app_process(void);

#endif /* APP_H */
