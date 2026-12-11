# Gambit PSP 🃏

Homebrew na **PSP**: pixelowy Texas Hold'em w stylu nowej platformy pokerowej Gambit od Chess.com.
Grasz z botami, korzystasz z wirtualnego coacha, przeglądasz rozdania po fakcie i zbierasz ranking ELO.

> ⚠️ To nieoficjalny projekt fanowski. Nie jest powiązany z Chess.com ani Gambit, nie jest przez nie wspierany ani zatwierdzony. Gra nie używa prawdziwych pieniędzy.

## 📥 Pobieranie

**[⬇ Pobierz EBOOT.PBP (najnowszy Release)](../../releases/latest)**

Wersja na Androida: [gambit-android](https://github.com/xJacobv/gambit-android)

## 🎮 Instalacja

**Prawdziwe PSP (z Custom Firmware):**
1. Podłącz PSP przez USB.
2. Skopiuj plik do `ms0:/PSP/GAME/GambitPSP/EBOOT.PBP`.
3. Na PSP otwórz **Game → Memory Stick → Gambit PSP**.

**Emulator PPSSPP:** otwórz `EBOOT.PBP` bezpośrednio.

## ✨ Co jest w grze

- **Quick 6-Max Table**: stół na 6 graczy, No-Limit Hold'em z botami
- **Heads-Up Duel**: pojedynek 1 na 1 z wybranym botem
- **Gambit Cup**: turniej Sit & Go z rosnącymi blindami
- **Virtual Coach Lessons**: 5 lekcji o pot odds i podejmowaniu decyzji
- 5 botów: Martin (800), Elena (1050), Nelson (1300), Sophia (1550), MagnusBot (1850)
- Hand Review z ocenami ruchów: Best / Good / Inaccuracy / Mistake / Blunder
- Ranking ELO zapisywany w `save.dat`

## 🕹️ Sterowanie

| Przycisk | Akcja |
|---|---|
| ← / → | Wybór akcji: Fold / Check-Call / Raise |
| ↑ / ↓ | Gotowe stawki: Min, 1/2 Pot, Pot, All-In |
| L / R | Zmiana stawki o 1 big blind |
| ✕ | Zatwierdzenie / następne rozdanie |
| △ | Podpowiedź coacha / Hand Review |
| □ | HUD z siłą ręki i liczbą outów |
| START | Pauza |

## 🔧 Budowanie ze źródeł

Potrzebny jest [PSPDEV toolchain](https://github.com/pspdev/pspdev) (Linux/WSL):

```bash
# toolchain rozpakowany do ~/pspdev
./build.sh
# wynik: EBOOT.PBP
```

Kod jest w C i korzysta z SDL2 (`src/`).

## Licencja

MIT
