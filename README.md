# Network Analyzer

Desktopowa aplikacja dla Windows do przeglądania urządzeń widocznych w lokalnej sieci IPv4. Pokazuje parametry wybranej karty sieciowej, wyszukuje aktywne hosty, rozpoznaje część urządzeń przez SSDP/UPnP, prezentuje wyniki w tabeli i na interaktywnej mapie, a dla wybranego hosta wykonuje ograniczone sprawdzenie popularnych portów TCP.

Używaj aplikacji wyłącznie w sieci, którą posiadasz lub masz zgodę testować.

## Zrzut ekranu

![Network Analyzer — widok główny](screenshots/overview.png)

## Funkcje

- wykrywanie interfejsów IPv4 oraz podgląd adresu, maski, bramy, DHCP i DNS;
- domyślny zakres skanowania wyliczany z adresu i maski aktualnej karty;
- wykrywanie hostów przez ARP, ICMP i połączenia TCP;
- nazwy hostów przez odwrotne DNS oraz nazwy urządzeń z SSDP/UPnP;
- filtrowana tabela urządzeń i interaktywna mapa topologii;
- szczegóły hosta i sprawdzenie portów TCP 21, 22, 23, 80, 135, 139, 443, 445, 3389 i 8080;
- anulowanie skanowania.

## Wymagania

- Windows 10 lub nowszy;
- Qt 6.10.2 dla zestawu MinGW 64-bit (lub zgodny zestaw Qt/MinGW wskazany przez zmienne środowiskowe);
- MinGW zgodny z używanym zestawem Qt.

Do budowania i uruchamiania nie jest potrzebny Qt Creator. Skrypty używają `qmake` i `mingw32-make`. Projekt korzysta z Windows IP Helper API i WinSock.

## Budowanie

Uruchom `build.bat` dwuklikiem, aby zbudować Release, albo wywołaj z wiersza poleceń:

```bat
build.bat release
build.bat debug
```

Wyniki są zapisywane w `build\standalone\release` i `build\standalone\debug`. Domyślne ścieżki Qt i MinGW to `C:\Qt\6.10.2\mingw_64` oraz `C:\Qt\Tools\mingw1310_64`. Dla innej instalacji ustaw je przed kompilacją:

```bat
set QT_DIR=D:\Qt\6.10.2\mingw_64
set MINGW_DIR=D:\Qt\Tools\mingw1310_64
build.bat release
```

`QT_DIR` musi zawierać `bin\qmake.exe`, a `MINGW_DIR` — `bin\mingw32-make.exe` i `bin\g++.exe`. Używaj kompilatora dostarczonego z tym samym zestawem Qt.

## Uruchamianie

Uruchom `run.bat`. Jeśli aplikacja nie została jeszcze zbudowana, skrypt najpierw uruchomi budowanie Release, a następnie otworzy program. Możesz wskazać konfigurację:

```bat
run.bat release
run.bat debug
```

`run.bat` ustawia `PATH` tak, aby Windows znajdował biblioteki DLL Qt i MinGW. Sam plik `.exe` nie jest przenośną paczką. Do uruchomienia na komputerze bez Qt trzeba wdrożyć biblioteki Qt (np. przez `windeployqt`) i wymagane biblioteki runtime MinGW.

## Zakres IP

W polu zakresu można podać wartości rozdzielone przecinkiem:

- pojedynczy adres: `192.168.1.20`;
- pełny zakres: `192.168.1.10-192.168.1.80`;
- skrócony ostatni oktet: `192.168.1.10-80`;
- wildcard ostatniego oktetu: `192.168.1.*`.

Maksymalny zakres pojedynczego skanowania to 65 536 adresów. Duże zakresy mogą trwać dłużej. Wyniki zależą od zapory, izolacji klientów Wi-Fi, VPN-u i odpowiedzi hosta na ARP, ICMP lub połączenia TCP. Brak wyniku nie oznacza, że urządzenie jest wyłączone.

## Ograniczenia

- producent urządzenia jest szacowany z wbudowanej, ograniczonej listy identyfikatorów OUI MAC;
- sprawdzana jest stała lista popularnych portów, więc nie jest to pełny skaner bezpieczeństwa;
- SSDP/UPnP działa dla urządzeń odpowiadających na multicast w tej samej sieci;
- aplikacja jest przygotowana dla Windows i zestawu Qt MinGW.

## Rozwiązywanie problemów

- **Brak `qmake.exe`** — zainstaluj Qt Base oraz zestaw MinGW i ustaw `QT_DIR` na katalog tego zestawu.
- **Brak `mingw32-make.exe` lub `g++.exe`** — ustaw `MINGW_DIR` na katalog MinGW pasujący do Qt.
- **Błąd biblioteki DLL** — uruchom przez `run.bat` i sprawdź, czy ścieżki Qt/MinGW wskazują zgodne wersje i architekturę.
- **Brak wykrytych urządzeń** — wybierz właściwą kartę, sprawdź zakres i reguły zapory; sieć gościnna może blokować komunikację między klientami.
- **Brama lub DNS ma wartość `N/A`** — sterownik lub konfiguracja karty może nie udostępniać tych danych systemowi.

## Pliki projektu

- `main.cpp` — punkt wejścia;
- `mainwindow.*` — interfejs i konfiguracja adapterów;
- `networkscanner.*` — wykrywanie aktywnych hostów;
- `networkmapview.*` — mapa sieci;
- `style.qss`, `resources.qrc` — styl interfejsu;
- `NetworkAnalyzer.pro` — konfiguracja qmake;
- `build.bat`, `run.bat` — budowanie i uruchamianie bez Qt Creatora.
