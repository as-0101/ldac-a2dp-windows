# Штатные механизмы установки Bluetooth-компонентов Microsoft

Дата: 2026-11-28. Область: CBS/DISM, Driver Store, SetupAPI, inbox против OEM. Донорские файлы не переинвентаризировались.

## Вывод по документированным интерфейсам

DISM `/Add-Package` обслуживает применимые CAB/MSU пакеты Windows. DISM `/Add-Driver`, Device Installation/SetupAPI и ответный файл `Microsoft-Windows-PnpCustomizationsNonWinPE` работают с INF драйверными пакетами для offline Driver Store; документация описывает их как out-of-box драйверы, которые далее могут выбрать Plug and Play. Для OEM-пакетов Windows публикует имя `oem*.inf`. Ссылки ниже не описывают процедуру превращения клиентского системного INF/SYS в серверный CBS пакет.

Системные INF без `CatalogFile` проверяются по системным каталогам Windows. Это правило позволяет ОС доверять собственным inbox пакетам внутри поддерживаемого образа. Оно само по себе не утверждает, что копирование INF/SYS из другой редакции становится компонентом CBS целевого образа.

Установленные на Server 2022 аудио профили A2DP/HFP и связанные службы отсутствуют. Четыре установленных Bluetooth CBS MUM в обслуживаемом образе не дают прямого доказательства наличия таких пакетов. Перенос MUM или слепое добавление клиентского CBS пакета без серверной package identity, applicability и payload не обоснован.

## CLOUD-001 — положительные контроли offline DISM

Прочитаны TASK.md и REVIEW.md из указанной проектной папки. Подтверждаю получение CLOUD-001. Результат записан в RESULT.md, STATUS.md сохранён ровно как READY.

В одном повышенном PowerShell-сеансе с DISM 10.0.20348.2849 на временной копии Server 2022 Datacenter Desktop Experience WIM index 4:
- Mount-Image: код 0.
- Get-MountedImageInfo: смонтированный путь совпал, Status Ok, Mounted Read/Write Yes.
- Windows\System32\config\SOFTWARE: файл найден и прочитан.
- /Get-CurrentEdition: код 87.
- /Get-Drivers /All: код 87.
- DISM log для двух последних команд: image session создан, DISM загружен из смонтированного образа, затем CDISMOSServiceManager::get_OSVersion завершился HRESULT 0x80070057.
- По инструкции CLOUD-001 Add-Driver не запускался, поскольку контрольные команды провалились.
- Образ отключён с /Discard, код 0. Рабочая ОС не менялась.

Локальный журнал: C:\A2DP-Research\cloud-001-dism-control.log. Это блокер измерительного стенда при определении версии офлайн целевой ОС. Проверка подписи, применимости и staging INF не достигнута. Следующий шаг — установить причину ошибки get_OSVersion средствами чтения метаданных WIM/Software hive и совместимости DISM tooling, не повторяя Add-Driver.

## Источники Microsoft

- [Driver Store](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/driver-store)
- [INF Version Section and system-supplied INF](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/inf-version-section)
- [Install an inbox driver or preinstalled driver](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/installing-an-in-box-driver-or-a-preinstalled-driver)
- [DISM driver servicing options](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-driver-servicing-command-line-options-s14?view=windows-11)
- [Offline image driver servicing](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/add-and-remove-drivers-to-an-offline-windows-image?view=windows-11)
- [DISM package servicing and applicability](https://learn.microsoft.com/en-us/windows-hardware/manufacture/desktop/dism-operating-system-package-servicing-command-line-options?view=windows-11)
- [PnpCustomizationsNonWinPE](https://learn.microsoft.com/en-us/windows-hardware/customize/desktop/unattend/microsoft-windows-pnpcustomizationsnonwinpe)

**Статус:** поддерживаемый путь для установки донорского INF через CBS пока не найден. Гипотеза о работе offline DISM Add-Driver остаётся экспериментально не проверенной из-за сбоя положительных контролей. Аппаратная работоспособность не проверялась.
