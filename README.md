# CartingProto 2.0

Переносимая C99-библиотека для обмена между устройствами карта. Не зависит от
CortexDeviceLib, DroneDevice, HAL/CMSIS, RTOS или динамической памяти.
Версия wire-протокола — **2**; с прошивками v1 несовместима. Центральный блок
и моторные платы необходимо обновлять согласованно.

## Модули

- `carting/core/frame.h`: кадр, CRC, потоковый парсер, sequence.
- `carting/common/device.h`: общие коды операций, информация и дескриптор.
- `carting/common/connection.h`: CONNECT, KEEPALIVE, DISCONNECT.
- `carting/common/parameter.h`: типизированные значения и описания параметров.
- `carting/common/fault.h`: общий CLEAR_FAULT; значения маски определяет устройство.
- `carting/common/endpoint.h`: общий endpoint и callbacks прикладных сервисов.
- `carting/devices/motor/{messages,types,parameters}.h`: моторный профиль.

`carting_proto.h` — необязательный общий заголовок. Общим устройствам достаточно
подключить `common/endpoint.h`: моторные типы в общие заголовки не входят.

## Кадр

Все многобайтовые значения передаются little-endian. Структуры C в линию не копируются.

| Смещение | Поле |
| --- | --- |
| 0 | SOF:u16 = 0xCA72 |
| 2 | version:u8 = 2 |
| 3 | type:u8 |
| 4 | payload_length:u8, 0..55 |
| 5 | sequence:u16 |
| 7 | payload |
| 7 + length | CRC16:u16 |

Полный кадр — до 64 байт. CRC16/CCITT-FALSE: polynomial 0x1021, init 0xFFFF,
без отражения и финального XOR; охватывает version..payload. Проверочный вектор
`123456789` → 0x29B1. Парсер принимает произвольную фрагментацию и склейку кадров,
отбрасывает другую версию и восстанавливает синхронизацию после повреждения.
Для каждой линии нужен свой парсер; повторный вход в тот же парсер из callback запрещён.

Sequence ответа повторяет sequence запроса. Для записей и управления принимаются
только более новые sequence с учётом переполнения u16; допустимое окно — менее 32768
номеров. Старший бит type выделен ответам, но ответы имеют явные имена `_RESPONSE`.
ACK — общий ответ с payload `request_type:u8, result:u8`.

## Общие операции

| Запрос | Код | Payload запроса | Успешный ответ |
| --- | --- | --- | --- |
| GET_INFO | 1 | пусто | INFO_RESPONSE (129) |
| CONNECT | 2 | client_nonce:u32, challenge:u32 | CONNECT_RESPONSE (130) |
| DISCONNECT | 3 | session_id:u32 | ACK |
| KEEPALIVE | 4 | session_id:u32 | KEEPALIVE_RESPONSE (132), session_id:u32 |
| GET_DESCRIPTOR | 5 | пусто | DESCRIPTOR_RESPONSE (133) |
| CLEAR_FAULT | 6 | session_id:u32, mask:u32 | ACK |
| GET_PARAMETER | 16 | id:u16 | PARAMETER_RESPONSE (144) |
| SET_PARAMETER | 17 | session_id:u32, id:u16, type:u8, length:u8, value | ACK |
| GET_PARAMETER_INFO | 18 | id:u16 | PARAMETER_INFO_RESPONSE (146) |

Ошибки запросов возвращаются в ACK. Код 18 теперь означает GET_PARAMETER_INFO;
команды SAVE_CONFIG, ARM и DISARM удалены. Диапазон 0x40..0x5F выделен моторному
профилю, 0x60..0x7F — приборной панели и следующим профилям.

INFO_RESPONSE: `uid[12], device_class:u16, model:u16, hardware_revision:u16,
firmware_version:u32, firmware_build:u32, descriptor_hash:u32, name_length:u8,
name[name_length]`. Название — до 22 байт без завершающего нуля в линии.
Нулевой firmware_build обозначает неизвестный идентификатор сборки.
Конфигурации и challenge в INFO нет.

DESCRIPTOR_RESPONSE: `schema_version:u16, profiles:u32, capabilities:u32`.
Схема 1 определяет профили motor=bit0, dashboard=bit1. Значение capabilities
интерпретируется по профилю. Моторный профиль: поддерживаемые режимы — биты 1..3,
число каналов — биты 8..15, поддержка рекуперативного торможения — бит 17.

## Соединение

1. GET_INFO/GET_DESCRIPTOR доступны без сессии и не меняют её состояние.
2. CONNECT с ненулевым client_nonce и challenge=0 получает challenge; session_id в ответе равен 0.
3. CONNECT с тем же client_nonce и выданным challenge подтверждает соединение.
4. CONNECT_RESPONSE содержит `client_nonce:u32, challenge:u32, session_id:u32,
   timeout_ms:u16`. Таймаут — 300 мс. CONNECT сам по себе не разрешает тягу.
5. Мастер отправляет свежий KEEPALIVE каждые 50 мс и проверяет ответы.
6. DISCONNECT или истечение 300 мс без нового KEEPALIVE отзывает сессию и вызывает
   прикладной callback остановки.

Нельзя вытеснить активного клиента новым CONNECT. Незавершённый challenge также
истекает через 300 мс. Boot challenge предоставляет прошивка. Эти токены служат
для свежести обмена на доверенной линии, а не для криптографической аутентификации.

Endpoint должен получать `cp_endpoint_tick(now_ms)` перед `cp_endpoint_feed`, даже
при отсутствии входящих байтов. Время u32 и sequence u16 обрабатывают переполнение.
Запросы чтения, моторные команды, повтор heartbeat и повтор CONNECT не продлевают
lease: только новый корректный KEEPALIVE активной сессии. Повторы последнего
успешного CONNECT или подтверждаемой записи возвращают сохранённый ответ без
повторного выполнения. Ключ повтора — тип, sequence и весь payload; изменённый
payload со старым sequence записи отклоняется. Кэш ограничен одной транзакцией.

## Параметры

Клиент выбирает ID из списка параметров для версии схемы устройства.
Моторный профиль со `schema_version=2` публикует список в `parameters.h`.
Убранные ID зарезервированы. GET_PARAMETER и GET_PARAMETER_INFO для неизвестного
ID возвращают ответ с `type=CP_PARAMETER_UNDEFINED` и пустым значением.

PARAMETER_RESPONSE: `id:u16, type:u8, length:u8, value[length]`.

| Тип | Код | Размер |
| --- | --- | --- |
| UNDEFINED | 0 | 0 |
| BOOL | 1 | 1, только 0/1 |
| INT32 | 2 | 4 |
| UINT32 | 3 | 4 |
| FLOAT32 | 4 | 4, IEEE-754 binary32 |
| STRING | 5 | 0..32 байта, длина явная |

Типы, длины и байтовый порядок проверяются кодеками. SET требует активную сессию,
описание параметра, право записи, правильные тип/размер и допустимое значение.
NaN/Inf при записи FLOAT32 запрещены. Связанные ограничения всей конфигурации
и условия безопасного изменения проверяет прошивка.

PARAMETER_INFO_RESPONSE: `id:u16, type:u8, flags:u8, capacity:u8, scale:i8,
min[4], max[4], default[4], name_length:u8, unit_length:u8, name, unit`.
Flags: readable=1, writable=2, persistent=4. Название — до 24 байт, единица — до 8.
Для численных scalar полей min/max/default имеют тип параметра; для BOOL значим
первый байт. Для STRING эти три поля зарезервированы и равны нулю; capacity
задаёт предел строки. Физическое значение равно переданному * 10^scale в unit.
В API строки имён дополнительно завершаются нулём.

**Успех SET сохраняемого параметра подтверждается после commit и проверки Flash.**
Повтор того же значения не должен изнашивать Flash. Ошибка записи возвращает
IO_ERROR; после неопределённого сбоя хранения клиент должен перечитать состояние.
Отдельной команды сохранения нет. Моторная прошивка сохраняет целую проверенную
конфигурацию в два банка с CRC и завершающим маркером; RAM публикуется после commit.

## Моторный профиль

| Операция | Код | Payload |
| --- | --- | --- |
| MOTOR_SET_CONTROL | 64 | session_id:u32, left:i16, right:i16, brake:u16, mode:u8, flags:u8 |
| MOTOR_GET_STATUS | 65 | пусто |
| MOTOR_SET_BUZZER | 66 | session_id:u32, enabled:u8 (0 или 1) |
| MOTOR_SET_CONFIG | 67 | session_id:u32, значения u16 в порядке CP_MOTOR_PARAMETERS (little-endian) |
| MOTOR_STATUS_RESPONSE | 193 | телеметрия, 54 байта |

MOTOR_SET_BUZZER и MOTOR_SET_CONFIG требуют активную сессию и возвращают ACK.
MOTOR_SET_CONFIG проверяет и сохраняет набор открытых параметров одной операцией.
MOTOR_SET_BUZZER включает и выключает звуковое оповещение. Его громкость
задаёт сохраняемый параметр `buzzer_volume` (0…100 %).

Режимы: VOLTAGE=1, SPEED=2, TORQUE=3. Left/right: -1000..1000, brake: 0..1000.
При ненулевом brake приёмник принудительно обнуляет left/right.
Flags: ENABLE=1, ACK_REQUESTED=2; остальные биты запрещены.

Для разрешения управления в новой сессии требуется:

1. SET_CONTROL с ENABLE=0 и нулевыми заданиями. Он отключает привод для выбега.
2. SET_CONTROL с ENABLE=1, тем же режимом и нулевыми заданиями после выполнения
   аппаратных блокировок: остановка, калибровка, исправность, отсутствие зарядки.
3. Только затем — рабочие задания 80 Гц. Обычно ACK_REQUESTED=0; ошибки таких
   кадров учитываются счётчиком rejected_controls без ответа на каждый кадр.

Включение и остановку центральный блок отправляет с ACK_REQUESTED=1.
Смена режима разрешена через остановку и повторное нейтральное включение.
Соединение для этого разрывать не требуется. CLEAR_FAULT тягу не возобновляет.

Таймаут моторной команды по умолчанию 100 мс независим от KEEPALIVE.
Только принятая новая команда продлевает управление. Потеря команд вызывает
отключение привода для выбега и отзыв сессии даже при исправном heartbeat.

Статус имеет поля (порядок wire): `session_id:u32, uptime_ms:u32, flags:u32,
battery_mv:u32, dc_left_ma:i32, dc_right_ma:i32, speed_left_rpm:i16,
speed_right_rpm:i16, iq_left_ma:i32, iq_right_ma:i32, temperature_deci_c:i16,
target_left:i16, target_right:i16, brake_requested:u16, brake_applied:u16,
last_control_sequence:u16, command_age_ms:u16, state:u8, mode:u8,
motor_error_left:u8, motor_error_right:u8`. Состояния/флаги определены в `types.h`.
GET_STATUS обычно запрашивается каждые 200 мс. Телеметрия не посылается самопроизвольно.

Для подключения моторного профиля общему endpoint передают service_flags,
service и service_context от CpMotorService. Протокол сессии и общие параметры
остаются в CpEndpoint; силовая логика — в callbacks CpMotorHooks.

## Сборка и проверки

```sh
cmake -S Libs/CartingProto -B build/protocol -DBUILD_TESTING=ON
cmake --build build/protocol
ctest --test-dir build/protocol --output-on-failure
```

Проверяются CRC, фрагментация и восстановление парсера, предельные размеры,
типизированные параметры, undefined, кэш повторов, чужие/старые сессии,
таймауты с переполнением времени и нейтральное разрешение моторного управления.
Тесты прошивок дополнительно связывают реальные endpoint, UART-транспорт и supervisor.
