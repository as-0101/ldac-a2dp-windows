# Штатные механизмы установки Bluetooth-компонентов Microsoft

Дата: 2026-11-28. Область: CBS/DISM, Driver Store, SetupAPI, inbox против OEM. Донорские файлы не переинвентаризировались.

## Вывод по документированным интерфейсам

DISM `/Add-Package` обслуживает применимые CAB/MSU пакеты Windows. DISM `/Add-Driver`, Device Installation/SetupAPI и ответный файл `Microsoft-Windows-PnpCustomizationsNonWinPE` работают с INF драйверными пакетами для offline Driver Store; документация описывает их как out-of-box драйверы, которые далее могут выбрать Plug and Play. Для OEM-пакетов Windows публикует имя `oem*.inf`. Ссылки ниже не описывают процедуру превращения клиентского системного INF/SYS в серверный CBS пакет.

Системные INF без `CatalogFile` проверяются по системным каталогам Windows. Это правило позволяет ОС доверять собственным inbox пакетам внутри поддерживаемого образа. Оно само по себе не утверждает, что копирование INF/SYS из другой редакции становится компонентом CBS целевого образа.

Установленные на Server 2022 аудио профили A2DP/HFP и связанные службы отсутствуют. Четыре установленных Bluetooth CBS MUM в обслуживаемом образе не дают прямого доказательства наличия таких пакетов. Перенос MUM или слепое добавление клиентского CBS пакета без серверной package identity, applicability и payload не обоснован.

## Эксперимент

Проверяем гипотезу, что DISM/CBS имеет отдельный штатный интерфейс для установки inbox INF из другой редакции в Driver Store без OEM staging. Попытка запросить инвентарь индексов WIM Windows Server 2022 командой DISM /Get-WimInfo остановилась до обработки образа. DISM возвратил Win32 error 740: для этого системного вызова требуется elevated shell. Тест не изменил систему и не проверил гипотезу. Он служит только ограничителем текущего экспериментального доступа. Вывод о невозможности механизма не делается.

## Следующий различающий тест

На отдельной VM Server 2022 проверить исходный, штатно подписанный пакет через offline `DISM /Image:<writable mounted VM image> /Add-Driver /Driver:<INF>` без `/ForceUnsigned`. Перед тестом сохранить скриншот/логи политики подписи и DriverStore; после команды сохранить её exit code, DISM log, `setupapi.offline.log`, package inventory `DISM /Get-Drivers` и hashes файлов. Затем сравнить результат с тем же INF на Windows 10 donor image. Дополнительно проверить исходный MUM/CAT как CBS package через `DISM /Add-Package` только в disposable образах, без `/IgnoreCheck`; наличие отдельного применимого CAB/MSU или package identity должно быть подтверждено до теста. Не выполнять это на рабочем Server.

## Источники Microsoft

- [Driver Store](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store)
- [INF Version Section and system-supplied INF](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-version-section)
- [Install an inbox driver or preinstalled driver](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/installing-an-in-box-driver-or-a-preinstalled-driver)
- [DISM driver servicing options](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14?view=windows-11)
- [Offline image driver servicing](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/add-and-remove-drivers-to-an-offline-windows-image?view=windows-11)
- [DISM package servicing and applicability](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-operating-system-package-servicing-command-line-options?view=windows-11)
- [PnpCustomizationsNonWinPE](https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-pnpcustomizationsnonwinpe)

**Статус:** гипотеза о альтернативном механизме остаётся не проверенной экспериментально. Аппаратная работоспособность не проверялась.
