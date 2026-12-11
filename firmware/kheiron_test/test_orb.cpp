// Prove del lettore .orb sul computer, senza scheda.
//   clang++ -std=c++17 -Wall -Wextra -I../kheiron test_orb.cpp -o test_orb && ./test_orb
// Con dei file come argomenti, li controlla e stampa gli errori come li vedrebbe il tablet.
#include <stdint.h>
#include <stdio.h>
#include <string>

#include "config.h"

struct Testo {
  const std::string &s;
  size_t i = 0;
  int leggi() { return i < s.size() ? (unsigned char)s[i++] : -1; }
};

struct FileC {
  FILE *f;
  int leggi() { return fgetc(f); }
};

static int falliti = 0, fatti = 0;

// `atteso`: codici attesi, nell'ordine, separati da spazi ("" = valido)
static void prova(const char *nome, const std::string &programma, const std::string &atteso) {
  orb::Validatore v(ROBOT_KHEIRON);
  Testo t{programma};
  orb::controlla(t, v);
  std::string trovati;
  for (int i = 0; i < v.conservati; i++) {
    if (!trovati.empty()) trovati += " ";
    trovati += v.errori[i].codice;
  }
  fatti++;
  if (trovati != atteso) {
    falliti++;
    printf("NO  %s\n    atteso: [%s]\n    trovato: [%s]\n", nome, atteso.c_str(), trovati.c_str());
    for (int i = 0; i < v.conservati; i++)
      printf("    %s riga %d: %s\n", v.errori[i].codice, v.errori[i].riga, v.errori[i].messaggio);
  } else {
    printf("ok  %s\n", nome);
  }
}

static const std::string TESTA = "ORB 1\nROBOT kheiron-6\n";

int main(int argc, char **argv) {
  if (argc > 1) {
    for (int a = 1; a < argc; a++) {
      FILE *f = fopen(argv[a], "rb");
      if (!f) { printf("%s: non si apre\n", argv[a]); continue; }
      FileC s{f};
      orb::Validatore v(ROBOT_KHEIRON);
      orb::controlla(s, v);
      fclose(f);
      printf("%s: %s\n", argv[a], v.valido() ? "valido" : "con errori");
      for (int i = 0; i < v.conservati; i++)
        printf("  %s riga %d: %s\n", v.errori[i].codice, v.errori[i].riga, v.errori[i].messaggio);
      if (v.totale > v.conservati) printf("  ... e altri %d\n", v.totale - v.conservati);
    }
    return 0;
  }

  prova("esempio della specifica",
        "ORB 1\nROBOT kheiron-6\n\nSPEED 50\nHOME\nGRIP 40\n", "E21 E13");
  prova("programma minimo", TESTA + "END\n", "");
  prova("esempio completo",
        TESTA +
            "SPEED 50\nHOME\nGRIP 20\nLOOP 3\n  PTP 30 -20 40 0 30 0\n"
            "  PTP 30 -35 45 0 30 0 V20     ; discesa lenta\n  GRIP 12\n  WAIT 0.5\nENDLOOP\nHOME\nEND\n",
        "");
  prova("righe di Windows (\\r\\n)", "ORB 1\r\nROBOT kheiron-6\r\nPTP 0 0 0 0 0 0\r\nEND\r\n", "");
  prova("senza a capo finale", TESTA + "END", "");
  prova("commenti e righe vuote", "; programma di prova\n\nORB 1 ; versione\nROBOT kheiron-6\n\n; fine\nEND\n", "");
  prova("file vuoto", "", "E12");
  prova("manca ORB", "ROBOT kheiron-6\nEND\n", "E12");
  prova("versione sbagliata", "ORB 2\nROBOT kheiron-6\nEND\n", "E12");
  prova("robot sbagliato", "ORB 1\nROBOT kuka-kr16\nEND\n", "E30");
  prova("manca ROBOT", "ORB 1\nHOME\nEND\n", "E30");
  prova("ORB a metà", TESTA + "ORB 1\nEND\n", "E10");
  prova("istruzione sconosciuta", TESTA + "LIN 0 0 0 0 0 0\nEND\n", "E10");
  prova("minuscolo", TESTA + "ptp 0 0 0 0 0 0\nEND\n", "E10");
  prova("virgola decimale", TESTA + "WAIT 1,5\nEND\n", "E10");
  prova("numero strano", TESTA + "WAIT 0x10\nEND\n", "E10");
  prova("PTP con 5 valori", TESTA + "PTP 0 0 0 0 0\nEND\n", "E11");
  prova("PTP con 7 valori", TESTA + "PTP 0 0 0 0 0 0 0\nEND\n", "E11");
  prova("HOME con argomenti", TESTA + "HOME 1\nEND\n", "E11");
  prova("J3 fuori limite", TESTA + "PTP 0 0 140 0 0 0\nEND\n", "E20");
  prova("J1 al limite esatto", TESTA + "PTP -150 0 0 0 0 0\nPTP 150 0 0 0 0 0\nEND\n", "");
  prova("pinza fuori limite", TESTA + "GRIP 25\nEND\n", "E21");
  prova("velocità 0", TESTA + "SPEED 0\nEND\n", "E22");
  prova("V fuori intervallo", TESTA + "PTP 0 0 0 0 0 0 V150\nEND\n", "E22");
  prova("WAIT troppo lungo", TESTA + "WAIT 601\nEND\n", "E22");
  prova("OUT senza uscite", TESTA + "OUT 1 ON\nEND\n", "E22");
  prova("WAIT IN senza ingressi", TESTA + "WAIT IN 1 ON\nEND\n", "E22");
  prova("LOOP 0", TESTA + "LOOP 0\nENDLOOP\nEND\n", "E22");
  prova("ENDLOOP in più", TESTA + "ENDLOOP\nEND\n", "E13");
  prova("LOOP non chiuso", TESTA + "LOOP 2\nHOME\n", "E13 E13");
  prova("END dentro LOOP", TESTA + "LOOP 2\nEND\n", "E13");
  prova("istruzione dopo END", TESTA + "END\nHOME\n", "E13");
  prova("manca END", TESTA + "HOME\n", "E13");
  prova("cinque LOOP annidati",
        TESTA + "LOOP 2\nLOOP 2\nLOOP 2\nLOOP 2\nLOOP 2\nENDLOOP\nENDLOOP\nENDLOOP\nENDLOOP\nEND\n", "E13");
  prova("quattro LOOP annidati",
        TESTA + "LOOP 2\nLOOP 2\nLOOP 2\nLOOP 2\nHOME\nENDLOOP\nENDLOOP\nENDLOOP\nENDLOOP\nEND\n", "");
  prova("riga troppo lunga", TESTA + "; " + std::string(250, 'x') + "\nEND\n", "E14");
  {
    std::string grande = TESTA;
    while (grande.size() < 300 * 1024) grande += "PTP 0 0 0 0 0 0 ; riempitivo per superare il limite\n";
    grande += "END\n";
    prova("file oltre 256 KB", grande, "E14");
  }
  {
    std::string lungo = TESTA;
    for (int i = 0; i < 10001; i++) lungo += "HOME\n";
    lungo += "END\n";
    prova("oltre 10.000 righe", lungo, "E14");
  }
  prova("più errori insieme", TESTA + "PTP 0 0 140 0 0 0\nGRIP 30\nfoo\n", "E20 E21 E10 E13");

  printf("\n%d prove, %d fallite\n", fatti, falliti);
  return falliti ? 1 : 0;
}
