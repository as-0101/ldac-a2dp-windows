# Штатные механизмы установки Bluetooth-компонентов Microsoft

Дата: 2026-11-28. Область: CBS/DISM, Driver Store, SetupAPI, inbox против OEM. Донорские файлы не переинвентаризировались.

## Вывод по документированным интерфейсам

DISM `/Add-Package` обслуживает применимые CAB/MSU пакеты Windows. DISM `/Add-Driver`, Device Installation/SetupAPI и ответный файл `Microsoft-Windows-PnpCustomizationsNonWinPE` работают с INF драйверными пакетами для offline Driver Store; документация описывает их как out-of-box драйверы, которые далее могут выбрать Plug and Play. Для OEM-пакетов Windows публикует имя `oem*.inf`. Ссылки ниже не описывают процедуру превращения клиентского системного INF/SYS в серверный CBS пакет.

Системные INF без `CatalogFile` проверяются по системным каталогам Windows. Это правило позволяет ОС доверять собственным inbox пакетам внутри поддерживаемого образа. Оно само по себе не утверждает, что копирование INF/SYS из другой редакции становится компонентом CBS целевого образа.

Установленные на Server 2022 аудио профили A2DP/HFP и связанные службы отсутствуют. Четыре установленных Bluetooth CBS MUM в обслуживаемом образе не дают прямого доказательства наличия таких пакетов. Перенос MUM или слепое добавление клиентского CBS пакета без серверной package identity, applicability и payload не обоснован.

## Эксперимент DISM offline Add-Driver

Целью было проверить, примет ли offline DISM оригинальный Microsoft inbox A2DP Source INF в Driver Store временной копии Server 2022 Datacenter Desktop Experience WIM, index 4. SHA-256 INF: `B97D1DD53BB6FD040CE5C2527015A09416C29FCBD6B528802D595CBDEEAD4A6A`.

Административный DISM успешно смонтировал временную копию WIM. `DISM /Image:<mount> /Add-Driver /Driver:<INF>` вернул код 87 с ошибкой инициализации. Последующий `/Get-Drivers /All` вернул тот же код. В `C:\Windows\Logs\DISM\dism.log` обе ошибки связаны с `CDISMOSServiceManager::get_OSVersion`, HRESULT `0x80070057`, при создании offline image session. Образ успешно размонтирован с `/Discard`, код 0.

Результат не достиг обработки INF, проверки подписи или применимости. Он ничего не доказывает о допустимости INF и не является повторным подтверждением `0xE000022F`. Причина текущей ошибки — инициализация DISM image session. `/ForceUnsigned` не использовался. Рабочая ОС не изменялась.

Локальные логи: `C:\A2DP-Research\dism-offline-inbox-vs-oem-experiment.log`, `scratch-server2022-mount-adddriver.log`, `scratch-server2022-mount-getdrivers.log`, `scratch-server2022-mount-unmount.log`.

Следующий шаг: в одном повышенном процессе выполнить mount и DISM PowerShell API или EXE; сохранить `setupapi.offline.log` и inventory. Отдельно исследовать root cause `0x80070057` перед повтором гипотезы.

## Источники Microsoft

- [Driver Store](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store)
- [INF Version Section and system-supplied INF](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-version-section)
- [Install an inbox driver or preinstalled driver](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/installing-an-in-box-driver-or-a-preinstalled-driver)
- [DISM driver servicing options](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14?view=windows-11)
- [Offline image driver servicing](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/add-and-remove-drivers-to-an-offline-windows-image?view=windows-11)
- [DISM package servicing and applicability](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-operating-system-package-servicing-command-line-options?view=windows-11)
- [PnpCustomizationsNonWinPE](https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-pnpcustomizationsnonwinpe)

**Статус:** поддерживаемый путь для установки донорского INF через CBS пока не найден. Гипотеза о работе offline DISM Add-Driver остаётся экспериментально не проверенной из-за ошибки инициализации. Аппаратная работоспособность не проверялась.
