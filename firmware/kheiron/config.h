// Configurazione di Kheiron: collegamenti, limiti, servo, pose.
// Stessi valori di Orbinel Motion (motion/js/robot.js): se cambiano lì, vanno cambiati qui.
// Il file .orb non può modificare niente di tutto questo.
#pragma once
#include <stdint.h>
#include "orb.h"

// --- Collegamenti (come il firmware ponte) ---
const int PIN_RX = 20;               // <- TX dell'adattatore
const int PIN_TX = 21;               // -> RX dell'adattatore
const int PIN_ARRESTO = 4;           // fungo, contatto NC verso GND
const int PIN_LED = 8;               // LED blu, acceso a livello basso
const long BAUD_BUS = 1000000;

// --- Wi-Fi del robot ---
// Rete "Kheiron-XXXX" (ultime cifre dell'indirizzo della scheda), indirizzo 192.168.4.1.
// Password: almeno 8 caratteri. Va cambiata e scritta sull'etichetta prima di consegnare il robot.
const char *const PASSWORD_WIFI = "cambia-questa-password";  // CAMBIALA prima di usare il robot

// --- Robot ---
const orb::Robot ROBOT_KHEIRON = {
  "kheiron-6",
  6,
  {-150, -100, -120, -170, -95, -170},          // limite minimo dei giunti, gradi
  {150, 100, 45, 170, 95, 170},                 // limite massimo
  0, 20,                                        // pinza, mm (come il cursore di Motion)
  0, 0,                                         // ingressi e uscite: pin ancora da decidere
};

struct ServoGiunto {
  uint8_t id;
  int8_t verso;                      // +1 o -1
  int16_t centro;                    // posizione del servo (0..4095) con il giunto a 0 gradi
};

const int MAX_SERVO_GIUNTO = 2;
const uint8_t SERVO_PER_GIUNTO[6] = {1, 2, 1, 1, 1, 1};
const ServoGiunto SERVO[6][MAX_SERVO_GIUNTO] = {
  {{1, 1, 2048}},
  {{2, 1, 2048}, {3, -1, 2048}},                // spalla: due servo a specchio
  {{4, 1, 2048}},
  {{5, 1, 2048}},
  {{6, 1, 2048}},
  {{7, 1, 2048}},
};

const uint8_t ID_PINZA = 8;
const int16_t PINZA_CHIUSA = 2048;   // posizione del servo con le dita chiuse
const int16_t PINZA_APERTA = 2700;   // posizione con le dita tutte aperte (20 mm)
const float PINZA_CORSA = 20;

const float PASSI_GRADO = 4096.0f / 360.0f;

const float VELOCITA_MAX = 60;       // °/s del giunto che si muove di più, a SPEED 100
const float SPEED_INIZIALE = 50;     // se il programma non dice SPEED: 30 °/s, come Motion
const float PINZA_VELOCITA_MAX = 800; // passi/s della pinza a SPEED 100
const uint8_t ACCELERAZIONE = 20;    // registro del servo, 0..254 (x 100 passi/s²), come Motion

const float HOME[6] = {0, 0, 0, 0, 0, 0};

// --- Controlli durante il movimento ---
const int TOLLERANZA_PASSI = 20;     // circa 1,8°: entro questa distanza il servo è arrivato
const int TEMPERATURA_MAX = 70;      // °C
const float TENSIONE_MIN = 10.0f;    // V
const float TENSIONE_MAX = 13.8f;

// --- Pin di ingressi e uscite (indice 0 = IN 1 / OUT 1); -1 = non collegato ---
const int PIN_IN[4] = {-1, -1, -1, -1};
const int PIN_OUT[4] = {-1, -1, -1, -1};
