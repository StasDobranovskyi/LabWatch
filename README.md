# LabWatch

Добрановський Станіслав Вадимович, ІО-36. Контроль лабораторного приладу: MPU6050, PIR і аналоговий LDR; режими очікування, роботи та обслуговування. PIR створює інформаційну подію. Середовище: Ubuntu 24.04, Docker, STM32 HAL, Wokwi; STM32C031C6, 48 МГц.

ЛР4 порівнює суперцикл і FreeRTOS 10.6.2 за однакових входів і на тій самій платі. Образ FreeRTOS із бітовою маскою пріоритетів за частоти 100 Гц потребує 27 064 Б Flash і 11 760 Б RAM. У парному S2 суперцикл пройшов 3 623 002 мс MCU, FreeRTOS зупинився після 2 505 000 мс MCU. FR-15 ротації журналу не виконано в обох версіях. Часову вимогу FR-13 не підтверджено для FreeRTOS. [Звіт ЛР4 (PDF)](docs/lab4/report.pdf) · [Організація задач](docs/rtos-design.md) · [Порівняння](docs/comparison.md) · [Результати ЛР4](docs/lab4-report.md).

Суперцикл для парних вимірів міститься в `baseline/lab3-observed`, а історичний варіант ЛР3 — у `baseline/lab3`. [Вимоги](docs/PRD.md) · [Задачі ЛР3](docs/tasks.md) · [Звіт ЛР3](docs/lab3/report.pdf).

```sh
make build-lab3-observed   # суперцикл для парних вимірів
make test
make sanitize
make build READY_BITMAP=1  # повний продукт FreeRTOS, 100 Гц
make build DIAG=1   # окремий kernel experiment, не повний продукт
```

UART 115200 8N1: `status`, `selftest`, `calibrate`, `mode idle|work|service`, `ack`, `imuaddr 0x68|0x69`, `version`, `stats`, `storage`, `journal dump`, `mark`.

У корені Wokwi відкриває виміряний FreeRTOS. Для суперциклу відкрийте `variants/super-loop` як окремий проєкт. Обидва стенди містять ELF/HEX та розкладку для демонстрації. Траси вимірів і їхні [SHA-256](docs/captures/lab4/SHA256SUMS) збережено окремо від нових захватів Wokwi.
