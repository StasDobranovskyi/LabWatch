# Інструменти вимірювання

`serial_capture.py` використовує [pySerial 3.5](https://github.com/pyserial/pyserial), BSD-3-Clause; `tools/requirements-capture.txt` фіксує версію. Годинник плану команд належить хосту. `loop://` перевіряє збирач, але не імітує мікроконтролер.

`analyze_vcd.py` читає VCD за допомогою [PyVCD 0.4.1](https://github.com/westerndigitalcorporation/pyvcd), MIT. Протоколи UART та I2C декодує зовнішній sigrok-cli 0.7.2 / libsigrokdecode 0.5.3 (GPL-2.0-or-later). Обгортка обробляє перекриті вікна з роздільністю 100 нс; для початку байта UART повертає спостережений фронт стартового біта. Вибіркова звірка не встановлює коректність для довільних трас. Зберігайте сирий VCD.

`make coverage` запускає GCC/gcov та [gcovr 7.2](https://github.com/gcovr/gcovr), BSD-3-Clause, у Docker. Пороги стосуються лише зазначених переносних файлів, не HAL, плати чи всієї програми; `tests/build/gcovr/coverage.json` містить обсяг результату. Результати різних методів не обов’язково збігаються.
