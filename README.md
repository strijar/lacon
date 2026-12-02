# Lacon

Компактная графическая библиотека для embedded-систем на C++17 на основе архитектуры, логики и проверенных алгоритмов LVGL. Цель — сделать LVGL компактнее и лаконичнее за счёт нативной объектной модели C++ и исключения ненужной функциональности. Чистое дерево исходников не означает разработку нового графического движка с нуля.

Эталон — LVGL из ветки release/v9.5, commit e69930b22c79def511f5985b3028d56d0b7dcf79: версия 9.5.0 с двумя исправлениями после релиза. Перед реализацией каждой подсистемы изучается соответствующий код LVGL и определяется минимальная адаптация в рамках согласованного функционального блока. Простые интерфейсы и необходимые изменения внутри блока выполняются самостоятельно; архитектурные решения и другие границы согласования определены в AGENTS.md. Сохраняются проверенные алгоритмы и архитектура графического конвейера: draw descriptors, draw tasks, layers и software renderer. Согласованные низкоуровневые C-файлы могут переноситься без переписывания на C++. Совместимость с API и ABI LVGL не требуется; Lacon не является обёрткой над ней.

Первое приложение — SDR-трансивер Sedna на Xilinx Zynq-7020 (Linux/Buildroot, Cortex-A9, NEON, HDMI). Функциональный ориентир — существующий Brass на LVGL 9.5. Поддержка микроконтроллеров не должна исключаться архитектурой, но конкретные MCU-порты пока не разрабатываются.

В перспективе — автоматическая генерация Python API из публичных C++ заголовков. Ядро не зависит от Python. DSP и управление трансивером находятся вне библиотеки.

## Организация

- `lvgl/` — оригинальная LVGL, подключаемая разработчиком; только для чтения.
- `src/` — исключительно исходники Lacon.
- `examples/` — небольшие самостоятельные примеры публичного C++ API.
- `CMakeLists.txt` — простая сборка библиотеки и примеров Object, Event, Foundation, Style, DrawBuffer, Draw, Display, Label/FreeType, Button/pointer input, Image и PNG; команды и зависимости — в STATUS.md.

Каталоги и файлы создаются только по мере необходимости. Сборка Lacon не должна зависеть от дерева LVGL. Правила работы — AGENTS.md, функциональный ориентир — REQUIREMENTS.md, порядок разработки — TODO.md, текущее состояние — STATUS.md.

При заимствовании кода сохранять оригинальные лицензионные уведомления и происхождение. Лицензию нового кода определяет разработчик.

## SDL-пример

Опциональный драйвер окна и пример собираются с `-DLACON_BUILD_SDL_EXAMPLE=ON`.
Требуются pkg-config и SDL2 development package версии 2.0.5+ (например, `libsdl2-dev` в Debian/Ubuntu). Ядро Lacon от SDL не зависит.

```sh
lacon_build_dir=$(mktemp -d /tmp/lacon-sdl-build.XXXXXX)
cmake -S . -B "$lacon_build_dir" -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build "$lacon_build_dir"
"$lacon_build_dir/sdl_example"
```

Окно 640×360 показывает сетку, движущийся прямоугольник и полупрозрачное перекрытие. Закрытие — Escape или крестик окна. Без оконной системы: `SDL_VIDEODRIVER=dummy "$lacon_build_dir/sdl_example" --frames 120`. Это конечный прогон вывода, а не визуальная проверка окна. Минимальный ввод мышью используется в примере Button ниже; библиотечные таймеры ещё не реализованы.

## Обработчики событий

Нешаблонный API принимает `EventCode`, `EventCallback` (`void (*)(Event &, void *)`)
и заимствованный `void *context`. Для методов есть короткая форма C++17:

```cpp
source->add_event_handler<&Window::on_changed>(EventCode::User, this);
source->remove_event_handler<&Window::on_changed>(EventCode::User, this);
```

Обе операции используют общий переходник; метод и статический тип указателя
receiver должны совпадать. Привязка метода не создаёт дополнительных объектов
и не выделяет память; сама регистрация выделяет память и возвращает `false`
при отказе, дубликате или нулевом callback/receiver. Удаление возвращает `false`,
если регистрации нет. Уникальность определяется тройкой код/callback/context.

Receiver не принадлежит источнику: независимый receiver обязан отписаться до
уничтожения. Окну, владеющему дочерними источниками, отписка перед уничтожением
всего дерева не нужна: деструкторы не должны отправлять события. После удаления
receiver нельзя обращаться к его полям, включая возврат из вложенного события.
Обработчики не должны выбрасывать исключения.

Сначала вызывается `Object::on_event`, затем callback в порядке регистрации.
`stop()` прекращает следующие вызовы этого события; `send_event()` возвращает
признак жизни источника. Пример `examples/events/main.cpp` показывает методы окна,
симметричную отписку, callback/context, вложенный обход и удаление родителя источника.

## Label и FreeType

При `LACON_USE_FREETYPE=ON` (по умолчанию) требуется FreeType development package
(например, `libfreetype6-dev`).
CMake находит системную библиотеку через `find_package(Freetype REQUIRED)`;
исходники FreeType и шрифты в репозиторий не копируются. Проверено с FreeType 2.10.4.
Растровый формат LVGL fmt_txt поддерживается отдельным конструктором `Font`; см. раздел «Растровые шрифты LVGL» ниже.

`Font(font_path, 24)` владеет FreeType face фиксированного размера; после создания
нужно проверить `valid()`. `Label::set_font(font)` заимствует ресурс, поэтому Font
должен пережить Label и все задачи рисования. Можно задать наследуемый
`StyleProperty::TextFont` через shared/local Style. Шрифта по умолчанию нет:
непустой Label без Font возвращает ошибку при рисовании, Display сохраняет запрос
перерисовки для повторной попытки.

Label копирует текст через `set_text()`, поддерживает UTF-8, Wrap/Clip, Left/Center/Right
(Auto = Left), цвет, прозрачность, неотрицательные межбуквенные/межстрочные интервалы
и padding. Геометрия задаётся пикселями либо через Layout; `text_size()` измеряет текст с padding и границей, но не
меняет размеры. Размер шрифта — 1..4096 пикселей. Используются scalable Unicode
шрифты, face 0, grayscale A8 и кернинг; неподдержанный символ рисуется как `.notdef`.
Нет shaping/BiDi, цветных emoji, fallback, декораций, анимации
и кэша глифов. Растеризацию выполняет FreeType, размещение и смешивание — логика LVGL.

Пример без оконной системы принимает путь к установленному TTF/OTF, необязательный
второй аргумент сохраняет изображение PPM. Команды после сборки, с переменной
`lacon_build_dir` из инструкции выше:

```sh
font_path=/path/to/font.ttf
"$lacon_build_dir/label" "$font_path" /tmp/lacon-label.ppm
"$lacon_build_dir/sdl_example" --font "$font_path"
# Конечный прогон без окна:
SDL_VIDEODRIVER=dummy "$lacon_build_dir/sdl_example" --font "$font_path" --frames 120
```

Для кириллицы выберите шрифт с соответствующими символами, например Noto Sans.
FreeType может выделять память при создании Font, измерении и растеризации;
ошибки возвращаются через `valid()`/`bool`. Текст и Font в прямом `Layer::text()`
заимствованы до завершения render/discard; менять или уничтожать их раньше нельзя.

## Button и pointer input

`Button` — кликабельный `Object`; дочерний `Label`, геометрия и стили
Default/Pressed/Disabled задаются приложением. Label по умолчанию не кликабелен:
нажатие на его текст получает кнопка. Обычный Object кликабелен; для пассивного
контейнера можно вызвать `set_clickable(false)`.

`PointerInput input(display)` связывает один указатель с Display без аллокаций.
Проверяйте `valid()`: второй PointerInput для того же Display отклоняется.
Драйвер передаёт абсолютную позицию и состояние основной кнопки через
`input.update(point, pressed)`. SDL-драйвер SdlPointerInput содержит PointerInput
и передаёт ему данные мыши из единого SdlEventLoop.
Поиск цели учитывает порядок детей, границы предков, hidden и clickable;
Disabled-объект блокирует нижние объекты, но не получает Pressed/Clicked.
Disabled родителя не распространяется автоматически на детей.

Новый press отправляет `Pressed`, затем `Pressing`; следующие down-данные —
`Pressing`. Отпускание над исходной доступной целью отправляет `Released`, затем
`Clicked`. Выход с цели даёт `PressLost`; возвращение с зажатой кнопкой не создаёт
нового клика. Базовый `Object::on_event` обновляет State::Pressed до прикладных
обработчиков; переопределения должны вызывать базовый метод. `Event::stop()`
останавливает только текущее событие; для отмены последовательности есть
`PointerInput::cancel()`. `Event::param()` содержит заимствованный PointerInput*.

Удаление цели/предка, включая вложенный callback, сбрасывает ссылку устройства
и блокирует новые нажатия до отпускания. Сброс работает и вне диспетчеризации.
`cancel()` также отправляет PressLost без Clicked и ждёт отпускания; SDL вызывает
его при выходе мыши из окна, потере фокуса и закрытии. Повторный update того же
устройства из callback отклоняется, вложенные Object events разрешены.

Display должен пережить PointerInput. Внутри update/cancel/poll нельзя уничтожать
сам PointerInput, SDL-драйвер ввода, цикл событий, Display или SDL-окно. Владение деревом Object не изменилось.
Это один поток и один указатель на Display; пока нет hover, encoder, long-press
и жестов. Press lock, Switch, прокрутка и клавиатурные группы описаны ниже.

Пример создаётся с `LACON_BUILD_SDL_EXAMPLE=ON`:

```sh
"$lacon_build_dir/button" "$font_path"
# Конечный прогон отображения без оконной системы:
SDL_VIDEODRIVER=dummy "$lacon_build_dir/button" "$font_path" --frames 120
```

В окне — Click со счётчиком и PNG-значком «плюс», Reset и Disabled.
Значок 24×24 с прозрачным фоном встроен в examples/button/icon_png.hpp и
декодируется один раз. Дочерний Image не перехватывает нажатия; буфер живёт
дольше дерева окна. Внешний PNG-файл для запуска не нужен. Цвет нажатой кнопки задаётся
селектором State::Pressed. Пример не подаёт входные данные вручную: библиотечный
`SdlEventLoop::poll()` читает очередь SDL, `SdlPointerInput` переводит данные мыши,
а `PointerInput` выполняет поиск цели, обработку состояний и отправку событий. `--frames` только ограничивает число
кадров; headless-прогон не заменяет интерактивную проверку мыши.

## Разделение SDL-вывода и ввода

- `SdlWindow : DisplayOutput` владеет окном, renderer и texture; выполняет flush/present
  и хранит состояние закрытия. Метода poll и обработки мыши в нём нет.
- `SdlPointerInput` владеет состоянием PointerInput, связанным с Display; обрабатывает
  мышь и отмену нажатия, но не читает очередь SDL.
- `EventLoop` — независимый от платформы интерфейс `bool poll() noexcept`.
- `SdlEventLoop : EventLoop` единолично читает очередь и направляет события окну и необязательному
  драйверу мыши. Второй живой цикл и рекурсивный poll отклоняются.

```cpp
SdlWindow window("Lacon", 640, 240);
Display display(root, buffer, window);
SdlPointerInput mouse(display);
SdlEventLoop sdl_events(window, &mouse);
// Проверить valid() у созданных объектов.
EventLoop &events = sdl_events;
while (events.poll()) {
    if (!display.refresh() || !window.present()) break;
}
```

Без мыши достаточно `SdlEventLoop events(window)`. Указатели в цикле заимствованы:
окно и ввод должны пережить цикл, Display — ввод, окно — Display. Ввод относится
к Display, выводимому в это окно. Backend пока поддерживает одно окно; события
чужих окон и неподдержанных устройств игнорируются. Не читать SDL_PollEvent
параллельно с SdlEventLoop. Закрытие/quit/Ctrl+Q отменяют ввод и завершают poll. Escape закрывает окно только
без клавиатурного драйвера; с ним отправляет Cancel.

Для этого разделения использована композиция: общий poll принадлежит очереди,
а вывод и ввод остаются самостоятельными компонентами. Множественное наследование
допускается правилами проекта при обоснованном упрощении дизайна.

`EventLoop` объявлен в `core/event_loop.hpp` и не зависит от SDL. `poll()` обрабатывает
доступные события без ожидания новых: true разрешает продолжить цикл даже при
пустой очереди, false означает завершение/ошибку. Refresh, present и темп кадров
остаются явными операциями приложения.

Первоисточник разделения — LVGL `src/drivers/sdl/lv_sdl_window.c`
(`sdl_event_handler`, единая очередь), `lv_sdl_mouse.c` и `src/indev/lv_indev.c`
(`lv_indev_read`). В самой LVGL SDL pump запускается таймером через
`lv_timer_handler`; класса EventLoop там нет. Интерфейс Lacon — согласованная
минимальная C++ адаптация этой границы, без переноса планировщика таймеров.

## Image из памяти

`Image` заимствует `const DrawBuffer *` через `set_source()`; `nullptr` очищает
источник. Поддерживаются RGB888, XRGB8888 и straight-alpha ARGB8888 с явным stride.
Буфер и его память должны жить дольше привязки и поставленных draw tasks;
reset/reshape/allocate/attach при активной привязке запрещены. После изменения
пикселей между refresh нужно вызвать `invalidate()` у каждого использующего их
Image. Ошибка установки источника сохраняет прежнюю привязку.

Геометрия задаётся пикселями либо через Layout: изображение рисуется в натуральном размере по центру
объекта с округлением LVGL и обрезается границами объекта/предков. Image по умолчанию
не перехватывает pointer input. Учитываются Main ImageOpacity и общая Opacity;
ImageRecolor пока не применяется. Масштабирование, поворот, tiling, PNG и файловые
декодеры в этот блок не входят. Перекрытие памяти источника и назначения запрещено.

`ImageDescriptor` и `Layer::image()` доступны и для собственных виджетов: позиция
задаёт абсолютный левый верхний угол. Видимая операция выделяет одну задачу;
рендеринг изображения дополнительную память не выделяет. Пример использует общий
RAM-источник, alpha, clipping, изменение пикселей и снятие привязки:

```sh
"$lacon_build_dir/image" /tmp/lacon-image.ppm
```

Аргумент PPM необязателен; оконная система и файлы изображений для запуска не нужны.

## PNG

При `LACON_USE_PNG=ON` (по умолчанию) требуется системная **libpng >= 1.6**
с simplified read API и stdio (и её
зависимость zlib); CMake использует `PNG::PNG`. Алгоритм декодирования взят из
адаптера LVGL `src/libs/libpng/lv_libpng.c`: libpng преобразует вход в 8-битный
BGRA, соответствующий straight-alpha ARGB8888 Lacon. Палитра, grayscale,
прозрачность tRNS, 16-битные каналы и interlace обрабатываются самой libpng.

`draw/png.hpp` предоставляет `load_png(path)` и `decode_png(data, size)`.
Обе функции синхронно возвращают новый **принадлежащий вызывающему DrawBuffer**
или `nullptr` при ошибке чтения, декодирования, размера или выделения памяти.
Передайте его в `Image::set_source()` и выполните `delete` после уничтожения всех
заимствующих Image и завершения draw tasks (либо после снятия всех привязок).
Входные байты и файл после возврата не удерживаются. Загрузка выделяет память
под результат и временные структуры libpng; кеша и автоматической загрузки
при отрисовке нет. Ошибка не меняет уже привязанное изображение.

```sh
cmake -S . -B "$lacon_build_dir" -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/png"                    # встроенный PNG из памяти
"$lacon_build_dir/png" picture.png /tmp/lacon-png.ppm
```

Пример декодирует PNG, рисует его существующим Image на чёрном фоне и по желанию
сохраняет результат в PPM. Трансформации и recolor отмечены в TODO как будущая
работа; в этом блоке они не реализованы.

## Python и пример Button (SWIG)

Опциональный `LACON_BUILD_PYTHON=ON` создаёт `lacon.py` / `_lacon.so` в
подкаталоге `python` сборки. Требуются CMake >= 3.18, SWIG >= 4.0 и Python 3
с development headers той же версии, что выбранный интерпретатор. Используются
Development.Module / Python3::Module. Обычная C++ сборка не требует Python/SWIG;
сгенерированные файлы не сохраняются в исходниках.

Для Python-аналога примера Button включите также существующую SDL-опцию:

```sh
cmake -S . -B "$lacon_build_dir" -DLACON_BUILD_PYTHON=ON \
    -DLACON_BUILD_SDL_EXAMPLE=ON \
    -DPython3_EXECUTABLE="$(command -v python3)"
cmake --build "$lacon_build_dir" -j2
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/main.py
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/lifetime.py
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/button.py "$font_path"
# Конечный запуск без оконной системы:
SDL_VIDEODRIVER=dummy PYTHONPATH="$lacon_build_dir/python" \
    python3 examples/python/button.py "$font_path" --frames 120
```

`button.py` создаёт окно 640×240: Click с PNG и счётчиком, Reset, Disabled,
дочерние Label/Image, стили состояний и обработчики — методы Python-класса Window.
PNG встроен в пример, шрифт задаётся аргументом. Ввод обрабатывает нативная цепочка
SdlEventLoop → SdlPointerInput → PointerInput → Button; Python вызывает
poll/refresh/present. Для освобождения Display и SDL используются вложенные `with`.

Методы генерируются из публичных C++ заголовков; `src/python/runtime.py` содержит
общие правила владения и привязку callbacks, `binding.cpp/.hpp` — небольшой
Python C API мост. Графические алгоритмы остаются в ядре. Экспортированы
геометрия, цвета, состояния/селекторы и числовые/цветовые local/shared styles, Font,
Label, Button, Image, DrawBuffer, PNG, Display и при включении SDL — его драйверы.
Enum представлены константами SWIG: `EventCode_Clicked`, `State_Pressed`,
`StyleProperty_BgColor` и т. п. Шрифт задаётся через `Label.set_font()`;
указательные значения стилей пока не экспортируются.

Владение и ограничения:

- Корень дерева принадлежит Python, native-дети — родителю C++. Обёртки детей
  и результаты обхода удерживают корень. `del child` не удаляет native-ребёнка.
  Все Object-обёртки имеют `thisown=False`; финализатор Python-корня удаляет его
  через общую запись жизни, только если native-объект ещё существует. Общая
  политика использует [правила SWIG](https://www.swig.org/Doc4.1/Python.html).
- Font и PNG/DrawBuffer, назначенные Label/Image, удерживаются до уничтожения
  соответствующего native-виджета, даже после замены ресурса. Display удерживает root/buffer/output,
  ввод — Display, цикл — window/input. `close()` и выход из `with` уничтожают
  ресурс до освобождения его зависимостей; живые заимствователи блокируют close.
  Повторное использование закрытого ресурса вызывает ReferenceError.
- Изменение layout DrawBuffer (allocate/reset/reshape) запрещено, пока он
  заимствован. `pixels()` возвращает копию bytes со stride, без доступа к сырому
  указателю. `decode_png(bytes)` и `load_png(path)` возвращают Python-owned буфер.
- `add_event_handler(code, callable)` / `remove_event_handler(code, callable)`
  принимают функции, лямбды и bound methods; callback получает Event. Повторная
  регистрация возвращает False. Python-корень удерживает callable до отписки или
  уничтожения дерева. Нет скрытой C++ strong-ссылки, мешающей Python GC.
- Event предоставляет code/target/stop/stopped только в течение callback; после
  возврата методы вызывают ReferenceError. Используется проверяемая
  [Python capsule](https://docs.python.org/3/c-api/capsule.html) вокруг стекового
  Event. После уничтожения цели внутри callback `target()` возвращает None,
  `stopped()` — True; сам Event действует до возврата callback.
  Порядок, stop, изменение списка и вложенная диспетчеризация остаются
  в существующем механизме Lacon/LVGL. `send_event(code)` не принимает void* param.
- Исключение Python останавливает событие и возвращается из send_event/poll в
  Python с исходным traceback. До возврата ошибочного poll новые Python callbacks
  не вызываются. C++ исключения и GIL release не используются; весь GUI API
  выполняется на главном Python-потоке. Активный ресурс нельзя закрывать из callback.

`object.destroy()` немедленно удаляет native-объект вместе с детьми; повторный
вызов безопасен. Все Python-обёртки уничтоженных объектов, включая результаты
обхода и аргументы других методов (`live.move_before(deleted)`), дают
ReferenceError. То же происходит после обычного C++ `delete`: старая обёртка
не становится живой при повторном использовании адреса. Поддерживаются удаление
из callback и вложенная диспетчеризация; send_event возвращает False, если цель
уничтожена (либо передаёт исключение Python, если обработчик его выбросил).
Display и pointer input сохраняют существующую обработку удаления корня/цели.

В ядре добавлен один необязательный ObjectDestructionObserver* и методы
observe_destruction/unobserve_destruction. Другой уже установленный наблюдатель
не заменяется. Наблюдатель заимствован: его нужно снять до собственного
уничтожения либо сохранить до уведомления. Hook вызывается один раз при входе
в базовый Object::~Object, после деструктора производного класса и перед детьми.
Он может только инвалидировать native-состояние: запрещены обращения к
разрушаемому Object, события, изменение дерева, Python-вызовы и освобождение
прикладных ресурсов. Ограничение на повторный вход из деструкторов сохраняется.

Python-привязка создаёт одну запись жизни на наблюдаемый Object и разделяет её
между обёртками. Hook только обнуляет указатель. На Python-границе удаляются
записи умерших объектов, обработчики и удерживаемые ресурсы; очередь удаления
Object не используется. Проверки SWIG выполняются после преобразования всех
аргументов и до native-вызова. Служебный реестр не удерживает Python-корни,
обработчики или ресурсы; циклы ссылок по-прежнему собираются Python GC.
При отказе выделения служебной записи возвращается MemoryError.

Низкоуровневые `_lacon`, `_python_*`, `this`, `thisown`, `_tree_owner`, `_lifetime`
и `__swig_destroy__` — служебные детали; не изменяйте и не вызывайте их вручную.
Удаление C++ и сборка мусора GUI-объектов, как и работа с ними, должны выполняться
на главном потоке. Наблюдатель не добавляет поддержку конкурентного удаления.

SWIG 4.0/4.1 не разбирает `template <auto ...>`: только для парсера auto заменён на
int в Object, шаблоны исключены из привязок и не инстанцируются. C++ компилятор
читает исходный заголовок. Только Python-модулю разрешены C++ exceptions и STL,
необходимые SWIG directors. Ошибки generated new преобразуются в MemoryError;
копии возвращаемых значений используют проверяемый nothrow new. Входные строки
заимствуют UTF-8 Python на время вызова; встроенный NUL отвергается с ValueError. Ядро сохраняет
-fno-exceptions/-fno-rtti. Модуль использует directors без RTTI, поскольку RTTI
ядра отсутствует; записи directors удаляются наблюдателем вместе с native Object.

Если CMake нашёл Python 3.11, но не Python3_INCLUDE_DIRS, установите development
пакет этой версии или явно выберите полный комплект через Python3_EXECUTABLE.
Удалять build не нужно. Запускайте модуль тем же интерпретатором, которым он
собран: расширения Python 3.6 и 3.11 несовместимы.

### Shared Style и виртуальные методы Python

`Style.set(property, number_or_color)`, `remove`, `reset` и `size` генерируются
из заголовка. `Object.add_style(style, selector)` удерживает Style по native-записи
жизни и селектору; `remove_style(style=None, selector=None)` снимает соответствующие
регистрации (None — wildcard). Пока Style используется, close запрещён; после
последней отписки либо удаления объектов он снова допустим. Несколько объектов
разделяют один native Style. После его изменения вызывайте invalidate() у
использующих его объектов/корней, как в C++. Указательные свойства пока скрыты;
Font задаётся через Label.set_font. Разрешение свойств, наследование и приоритеты
полностью остаются в существующем ядре, без Python-копии алгоритма.

Подклассы Object/Button/Label/Image могут переопределять `on_event(event)` и
`on_draw(layer)`. Вызов из C++ попадает в Python через генерируемые SWIG directors.
`super().on_event(event)` сохраняет базовые переходы Pressed/Released;
`super().on_draw(layer)` сохраняет фон/содержимое базового виджета. Hooks открыты
в C++ для квалифицированного вызова базовой реализации из bindings; прикладная
диспетчеризация по-прежнему идёт через send_event и Display.

on_event предшествует callbacks, поддерживает stop, вложенность и немедленное
уничтожение объекта/родителя. После удаления нельзя обращаться к native-методам
self или вызывать super; Event.target() становится None. Исключение останавливает
событие и возвращается на Python-границе без C++ unwind через noexcept.
Native-родитель удерживает Python-поведение дочерних подклассов через видимый
Python GC реестр корня; собственных strong Python-ссылок directors не держат.

on_draw обязан вернуть bool. Layer — заимствованное представление только на время
вызова: доступны bounds/clip/valid/has_tasks, fill(area, FillDescriptor) и
line(LineDescriptor). Сохранённый
Layer после возврата даёт ReferenceError. Во время рисования Python API запрещает
события, изменение дерева/стилей/геометрии, уничтожение и повторный refresh.
Ошибка override возвращается из refresh; False сохраняет обычный контракт отказа
рисования. Text/image draw tasks из Python пока не экспортированы: их ресурсы
заимствуются до завершения render, а не только до возврата on_draw. Для текста и
изображений используются Label и Image. Overrides драйверов в этот блок не входят.

Пример `examples/python/overrides.py` показывает shared Style, виртуальные события,
stop, вызов super, сохранение дочернего Python-подкласса, удаление во вложенном
событии, исключение после удаления и рисование примитива. Запуск:

```sh
PYTHONPATH=build-python/python python3 examples/python/overrides.py
```

При сборке с SDL он также открывает небольшое окно на один кадр; для запуска без
окна можно задать `SDL_VIDEODRIVER=dummy`. Служебные `_directors`, `_styles`,
`_event_view`, `_callback_scope` и SWIG `__disown__` не являются прикладным API.


## Layout и Flex

Адаптированы LVGL `src/layouts/flex/lv_flex.c`, `src/core/lv_obj_pos.c` и
intrinsic sizing Label/Image. Сохранены разбиение на tracks, порядок reverse,
распределение grow с повторным ограничением min/max, округление и placement.
Вместо индексов массива используются соседние Object; grow descriptors выделяются
одним проверяемым массивом на track. Grid и scrolling описаны ниже. RTL, transforms/translate,
Align для свободных объектов и события изменения геометрии в блок не входят.

`set_flex_flow(FlexFlow::Row/Column/RowWrap/ColumnWrap/...Reverse)` включает Flex;
`set_layout(Layout::None)` выключает его. `set_flex_grow(1..255)` задаёт вес ребёнка,
0 — фиксированный размер. `FlexMainPlace`, `FlexCrossPlace`, `FlexTrackPlace`
задаются через Style/set_local_style значениями `FlexAlign`: Start/End/Center,
SpaceEvenly/SpaceAround/SpaceBetween. Для cross допустимы только первые три.
Свойства Flex разделяются и выбираются по состояниям обычным механизмом Style.

PadLeft/Right/Top/Bottom формируют content box; PadColumn — горизонтальный,
PadRow — вертикальный промежуток. Поддержаны неотрицательные margins. Скрытые
объекты и `ignore_layout()` исключены из Flex; ignore оставляет свободное
позиционирование. Объекты внутри Flex сохраняют порядок дерева; reverse меняет
только порядок размещения. `position()` и set_position отсчитываются от content
origin родителя, absolute_position/local_to_absolute сохраняют абсолютную семантику.

Существующие `set_size`/`set_position` сохраняют немедленную пиксельную геометрию
и её базовое значение. При layout явно заданные Style Width/Height/X/Y имеют
приоритет над этим базовым значением; Flex управляет позицией и grown-размером.
`set_width`/`set_height` записывают локальный стиль и принимают пиксели,
`percent(n)` или `size_content`. Чтобы вернуться к пиксельному базовому размеру,
снимите соответствующее свойство стиля. MinWidth/MaxWidth/MinHeight/MaxHeight
применяются при расчёте размеров и grow.

Проценты используют content size родителя и вычитают margins. У корня нет
процентного reference: такой размер даёт false из update_layout. size_content
учитывает intrinsic размер (Label с Font, Image с источником), детей и padding.
Процентно-зависимые размеры детей исключаются из расчёта content родителя, как
в LVGL; wrap отключён вдоль content main axis, кроме оси, управляемой grow или Grid Stretch.
Обычный Object имеет нулевой intrinsic размер. Для content-sized Label нужен Font.

`update_layout()` обрабатывает целое дерево от корня, children first, повторяя
проход до стабилизации. Геттеры читают текущую геометрию; для немедленного результата
вызовите update_layout. Display::refresh и PointerInput делают это автоматически;
Display::pending учитывает и layout. Изменение дерева, геометрии, текста, источника,
видимости, состояний или локальных/прикреплённых стилей запрашивает пересчёт.
После непосредственного изменения shared Style вызовите Object::invalidate или
Display::invalidate у затронутых деревьев. Ради компактности dirty-флаг относится
к корню и проход проверяет всё дерево; отдельного scheduler/registry нет.

Ошибка аллокации, неверное значение свойства, выход координат за диапазон или
отсутствие стабилизации за 64 прохода возвращает false. Уже обновлённая геометрия
остаётся валидной; дерево сохраняет dirty-флаг для повторной попытки. Пиксельные
сеттеры сохраняют прежнюю проверку до изменения дерева. Не менять дерево и не
вызывать события/удаление из C++ measure_content; этот hook не экспортирован
для Python overrides. Сборка с Python автоматически экспортирует обычный Layout API.

```sh
"$lacon_build_dir/layout" /path/to/font.ttf
PYTHONPATH=build-python/python python3 examples/python/layout.py /path/to/font.ttf
# Для ограниченного прогона без окна:
SDL_VIDEODRIVER=dummy PYTHONPATH=build-python/python \
    python3 examples/python/layout.py /path/to/font.ttf --frames 120
```

Оба примера — визуальные SDL-приложения с одинаковой сценой 800×520. Для C++
цель layout создаётся при `LACON_BUILD_SDL_EXAMPLE=ON`; путь к Font обязателен.
Видны фиксированный размер, grow 1 с min/max, grow 2, проценты, wrap и content height.
Кнопки Resize, Reverse и Hide/show Two меняют ширину панели, порядок и видимость
элемента. Окно остаётся открытым до закрытия/Ctrl+Q; `--frames 120` ограничивает
прогон. Размер SDL-окна фиксирован, Resize меняет ширину панели внутри него.

Общий запуск вынесен в `examples/common/sdl_app.hpp/.cpp` (CMake-цель
`lacon_example_sdl`) и `examples/python/sdl_app.py`. В этих файлах только разбор
аргументов и создание DrawBuffer/Display/SDL output/input/event loop с правильным
порядком уничтожения. Сцена и прикладные callbacks остаются в каждом примере;
чтение SDL-событий выполняет существующий библиотечный SdlEventLoop. Следующие
примеры также должны иметь визуальный SDL-режим — правило закреплено в AGENTS.md.

```sh
cmake -S . -B build-sdl -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-sdl --target layout
./build-sdl/layout /path/to/font.ttf
SDL_VIDEODRIVER=dummy ./build-sdl/layout /path/to/font.ttf --frames 120
```

Следующие блоки перечислены в TODO.md.


## Grid

Адаптирован LVGL `src/layouts/grid/lv_grid.c/.h`: расчёт фиксированных/CONTENT/FR
треков, последовательное распределение FR с округлением остатка, spans и placement.
Реализация — `src/layouts/grid.cpp`; используются существующие Style и проход Layout,
без новых полей Object. Два временных массива треков освобождаются RAII, в том числе
при ошибке. Арифметика промежуточных расчётов расширена до int64_t, индексы и spans
проверяются до обращения к трекам. Нет subgrid, RTL, translate и layout events.

```cpp
static constexpr int32_t columns[] = {120, grid_fr(1), grid_fr(2), grid_template_last};
static constexpr int32_t rows[] = {grid_content, grid_fr(1), grid_template_last};
// Проверяйте bool-результаты сеттеров и update_layout().
container.set_grid_template(columns, rows); // Также включает Layout::Grid.
child.set_grid_cell(GridAlign::Stretch, 1, 2, GridAlign::Center, 0, 1);
```

Массивы непустые и заканчиваются `grid_template_last`. Размер трека: пиксели
0..grid_content-1, `grid_content` или `grid_fr(1..99)`; проценты здесь не применяются.
Как в LVGL, массивы заимствованы: они должны оставаться доступными до последнего
использования стиля/объекта. Отсутствующий sentinel или висячий указатель нарушает
контракт. После изменения содержимого массива требуется invalidate(). Для shared
стилей используются указательные GridColumnDescriptor/GridRowDescriptor; их
приоритеты и выбор по состояниям обычные. Составной сеттер может при отказе
аллокации оставить уже установленные свойства — разрешён повтор вызова.

GridColumnAlign/GridRowAlign задают размещение треков: Start, Center, End,
SpaceEvenly, SpaceAround, SpaceBetween. Spaced-выравнивания заменяют заданный gap,
единственный трек центрируется; при content-размере контейнера размещение начинается
с нуля с заданным gap. PadColumn/PadRow и padding работают как в Flex.

GridCellColumnPosition/Span, GridCellRowPosition/Span, GridCellXAlign/YAlign
описывают ячейку. Индексы с нуля; span по умолчанию 1. В ячейке доступны
Start/Center/End/Stretch. Stretch, как в LVGL Grid, переопределяет размер оси,
включая min/max; margins вычитаются, отрицательный результат ограничивается нулём.
При выходе из Stretch восстанавливается размер из стиля/пиксельного baseline.
Нулевой span исключает размещение объекта сеткой; hidden/ignore_layout также
исключены. Ошибочные индексы/span возвращают false из update_layout, сохраняя
возможность исправления и повтора. Порядок детей и владение не меняются.

CONTENT-трек измеряет текущие размеры только видимых участвующих детей с span=1,
без margins, как LVGL. Размер контейнера size_content по-прежнему определяется
границами детей; пустые треки сами по себе его не расширяют. Не создавайте циклическую
зависимость CONTENT-трека от растянутого ребёнка или процентов: при отсутствии
стабилизации действует общий предел 64 прохода. Обычные вложенные Grid/Flex
поддерживаются, включая Flex Wrap внутри растянутой Grid-ячейки.

В Python экспортируются enums, числовые свойства и set_grid_cell. Регистрация
заимствованных массивов set_grid_template пока не экспортирована: сохранён запрет
на сырые указатели в Python API. Безопасное представление шаблонов сетки для Python
не входит в этот блок; новый визуальный пример написан на C++.

```sh
cmake -S . -B build-sdl -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-sdl --target grid
./build-sdl/grid /path/to/font.ttf
# Ограниченный запуск без рабочего стола:
SDL_VIDEODRIVER=dummy ./build-sdl/grid /path/to/font.ttf --frames 120
```

Пример `examples/grid/main.cpp` использует общий SDL-модуль примеров. Resize меняет
размер панели; Align cell переключает Start/Center/End/Stretch центральной кнопки;
Hide/show скрывает и возвращает нижнюю ячейку. Видны CONTENT-строка, FR 1:2 и
объединение строк/колонок. По умолчанию окно работает до закрытия/Ctrl+Q.


## Прокрутка контейнеров

Адаптированы LVGL `src/core/lv_obj_scroll.c`, `src/core/lv_obj_pos.c`,
`src/indev/lv_indev_scroll.c` и SDL mouse/window routing. Сохранены расчёт границ
по детям, bounded scroll, перемещение абсолютных координат поддерева, коррекция
после уменьшения содержимого, порог/выбор оси и поиск прокручиваемого предка.
Размер и позиция auto scrollbar вычисляются по алгоритму LVGL с минимумом 10 px.

```cpp
container.set_scroll_direction(ScrollDirection::Vertical); // Проверять bool.
container.scroll_to(0, 120);  // Показать содержимое ниже на 120 px.
container.scroll_by(0, -40);  // Как LVGL: сдвинуть содержимое вверх ещё на 40 px.
```

`ScrollDirection` — None/Horizontal/Vertical/Both. По умолчанию None, ввод явно
включается у контейнера. Маска ограничивает ввод/полосы, но не программные scroll_to/
scroll_by. Offset всегда неотрицателен и ограничен содержимым. `scroll_x/y()` и
`scroll_extent()` читают текущую геометрию; перед чтением изменённого дерева можно
вызвать update_layout. Скролл-сеттеры пересчитывают layout автоматически.

Граница содержимого определяется видимыми непосредственными детьми с учётом
правого/нижнего margin и padding. ignore_layout не исключает ребёнка из scroll
bounds. Отрицательное содержимое слева/сверху не создаёт дополнительного диапазона.
`position()` и set_position работают с логическими координатами, не меняющимися
от прокрутки; absolute_position/area — с текущими экранными. Новые дети создаются
с учётом offset. Flex/Grid и content sizing сохраняют логическую геометрию.

После удаления/скрытия детей или resize Layout ограничивает прежний offset новым
диапазоном. Коррекция выполняется без событий: общий проход Layout по-прежнему
не вызывает прикладные callbacks. Сам объект и его собственное on_draw не
сдвигаются: это прокрутка **детей контейнера**, не внутреннего текста Label или
изображения Image. Для таких случаев поместите виджет в контейнер.

Синхронный scroll_to/scroll_by отправляет ScrollBegin → Scroll (если был сдвиг) →
ScrollEnd; no-op не отправляет событий. param равен nullptr. Базовый on_event
управляет State::Scrolled. stop() останавливает только текущую цепочку обработчиков,
не движение. Сеттер возвращает false при ошибке layout/координат, повторном входе
в незавершённую программную прокрутку или Scroll callback, а также при уничтожении
источника. ScrollEnd завершает операцию и может начать новую. После ScrollBegin
геометрия проверяется заново: callback может изменить дерево. Удаление источника
или предка, в том числе из вложенного события, разрешено; после потенциального
удаления вызывающий код не должен обращаться к объекту.

PointerInput захватывает ближайшего доступного предка с местом для движения после
10 px по доминирующей оси (при равенстве — вертикаль). Когда внутренний контейнер
уже у границы, поиск может выбрать внешний; после захвата цель и ось фиксированы
до отпускания. Inertia/elastic fallback и передача остатка движения во время
захваченного drag не реализованы. При начале drag снимается Pressed, Clicked
подавляется; Pressing продолжается, Released приходит исходной живой доступной
цели даже вне её области. Cancel/потеря фокуса заканчивают drag; уничтожение
участника очищает ссылки и состояния без callbacks из деструкторов.

`PointerInput::wheel(point, dx, dy)` принимает пиксельный сдвиг содержимого в той же
системе знаков, что scroll_by. Колесо игнорируется при удерживаемой кнопке.
SDL преобразует целые ticks в 40 px, учитывает FLIPPED, выбирает доминирующую ось.
Для SDL ≥2.26 используется позиция из wheel event, для старых версий —
SDL_GetMouseState. Дробные precise wheel ticks пока не используются.

Полосы автоматически появляются при ненулевом диапазоне разрешённой оси.
Задайте у `Part::Scrollbar` Width, BgColor, BgOpacity и нужные PadLeft/Right/Top/Bottom;
нулевая ширина или opacity скрывает их. Display рисует полосы **после детей** через
существующие fill tasks с clipping. Полосы пока не интерактивны; режимов On/Active,
скруглений и отдельного виджета scrollbar нет. Также не входят snap, анимации,
RTL, floating children, scroll-to-view и прокрутка собственного рисунка виджета.

Новый обычный Object API автоматически экспортируется в Python, включая события
и проверки времени жизни. C++/Python-примеры показывают вертикальный список,
вложенный горизонтальный ряд карточек, подавление кликов при drag, Home/End,
Resize и удаление последней строки с корректировкой offset. Используется общий
SDL-код примеров; по умолчанию работа до закрытия/Ctrl+Q.

```sh
cmake -S . -B build-sdl -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-sdl --target scroll
./build-sdl/scroll /path/to/font.ttf
PYTHONPATH=build-python/python python3 examples/python/scroll.py /path/to/font.ttf
# Ограниченный прогон без рабочего стола:
SDL_VIDEODRIVER=dummy ./build-sdl/scroll /path/to/font.ttf --frames 120
```


## Скруглённые прямоугольники и границы

`FillDescriptor::radius` скругляет заливку; `Layer::border(area, descriptor)`
добавляет отдельную задачу границы. `BorderDescriptor` содержит color, width,
radius, opacity и sides. Допустимы комбинации Left/Right/Top/Bottom, включая
None и Full; Internal не поддерживается. Radius и width — от 0 до coord_max,
радиус ограничивается половиной меньшей стороны. Дескрипторы копируются в задачи.

Сохранены AA4-расчёт окружности и радиусная маска LVGL из lv_draw_sw_mask.c,
внешняя/обратная внутренняя маска границы из lv_draw_sw_border.c и правила
заливки lv_draw_sw_fill.c/lv_draw_rect.c. Поддерживаются RGB888, XRGB8888,
straight-alpha ARGB8888, clipping и прозрачность. Вместо глобального кэша окружностей
используется локальная память одной задачи. При отказе выделения памяти
render_software возвращает false и освобождает оставшиеся задачи; Display сохраняет
запрос полного повторного рисования. Уже завершённые задачи не откатываются.

Object использует Radius, BorderWidth/Color/Opacity/Side/Post. BorderPost рисует
границу после детей, до scrollbar; по умолчанию граница рисуется вместе с фоном.
Как в LVGL, непрозрачная толстая граница уменьшает скруглённый фон на один пиксель
для устранения цветной каймы. Граница занимает место вместе с padding даже при
нулевой прозрачности: это учитывают позиции детей, content/percent sizing,
Flex/Grid, Label и scrolling. Производный on_draw вызывает базовый метод,
если ему нужен стандартный фон и обычная граница.

Radius не скругляет clipping дочерних объектов и hit testing. ClipCorner, тени,
outline, градиенты и трансформации в этот блок не входят.

Визуальные примеры (CMake с SDL; для Python также включить Python-модуль):

```sh
"$lacon_build_dir/rect" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/rect.py /path/to/font.ttf
```

C++ показывает квадратные/скруглённые формы, pill, отдельные стороны, толстую
границу, прозрачность и BorderPost. Кнопки переключают радиус, прозрачность и
порядок рисования. Python показывает новые дескрипторы через on_draw.
По умолчанию окно открыто до закрытия/Ctrl+Q; `--frames 120` ограничивает прогон.


## Slider

`Slider` — одинарный ползунок на основе `lv_slider.c` и обычного режима `lv_bar.c`
LVGL 9.5. Отдельный Bar не добавлен. Конструктор не выделяет ресурсы; родитель
владеет Slider так же, как остальными Object. Начальные пределы — 0..100,
значение — 0; геометрию и стили задаёт приложение.

```cpp
slider->set_range(-100, 100);
slider->set_value(25);
slider->add_event_handler<&Window::on_changed>(EventCode::ValueChanged, this);
```

`set_range` принимает полный диапазон int32_t. Обратный порядок аргументов
меняет направление; minimum/maximum возвращают отсортированные пределы,
reversed — направление. Равные пределы допустимы. set_value и set_range
ограничивают значение диапазоном и **не отправляют** ValueChanged, как в LVGL.
Промежуточные вычисления расширены до int64_t, координата ограничивается перед
умножением. Анимации нет.

`SliderOrientation::Auto` выбирает горизонталь при width >= height; доступны
Horizontal и Vertical. Обычная вертикаль растёт снизу вверх. Сохраняются
целочисленное округление координаты в значение и включительные границы LVGL.
Нажатие без движения меняет значение при отпускании; drag начинается с 10 px
по оси ползунка. PointerInput передаёт себя в param событий ввода; прикладной код
не должен подменять этот указатель. ValueChanged имеет nullptr param; указатель вызывает его при изменении значения,
а клавиатурные стрелки также сообщают о достижении предела, как в LVGL. Callback может удалить Slider или его
родителя; после такого вложенного события производный on_event обязан проверить
Event::stopped() до доступа к членам, как и у Object.

Нажатие удерживается за пределами ползунка. Отмена/focus loss/PressLost сохраняют
последнее значение, не пересчитывая его по координате отмены. До захвата ручки
жест поперёк оси может прокручивать родителя; вдоль оси он принадлежит Slider.
После начала drag обе оси остаются у ползунка. Disabled запрещает ввод.
Программное изменение значения разрешено и в Disabled.

Main задаёт дорожку, Indicator — заполнение, Knob — ручку. Используются текущие
rectangle styles: BgColor/BgOpacity/Radius и Border*. Main padding уменьшает
область индикатора, Knob padding увеличивает ручку; размер ручки вдоль оси равен
толщине дорожки. Цвета по умолчанию темой не задаются. Положительная длина
индикатора вычисляется как в LVGL; индикатор длиной <=1 px не рисуется.
Каждая часть имеет собственное скругление; маскирования индикатора формой Main
и ClipCorner здесь нет. BorderPost относится к Main, границы частей рисуются сразу.

Для выступающей ручки адаптированы ext_draw_size и PRESS_LOCK/scroll chain LVGL:
нативные query hooks без новых служебных полей Object. draw_bounds включает
декорации; Display использует его для собственного рисунка, а детей продолжает
обрезать area родителя. Ввод Slider использует расширенную прямоугольную область;
точного кругового hit-test нет. Изменения локальных стилей/состояния инвалидируют
старую и новую область. При изменении shared Style, уменьшающем область рисунка,
вызовите invalidate до и после изменения либо Display::invalidate после него.
При уничтожении Slider его прежняя область также инвалидируется.

Не входят два значения/Range, Symmetrical, RTL и encoder,
анимации, тени и темы. Новые native hooks не являются Python override points;
on_event/on_draw и обычный API Slider экспортируются через существующий SWIG.

```sh
"$lacon_build_dir/slider" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/slider.py /path/to/font.ttf
```

C++ показывает горизонтальный, обратный и вертикальный ползунки, текущие значения
и переключатель Disabled. Python показывает native Slider с Python callback.
Оба используют общий SDL-модуль, работают до закрытия/Ctrl+Q; `--frames 30`
ограничивает прогон.


## Switch

`Switch` адаптирует `widgets/switch/lv_switch.c` и checkable-переход при Released
из `core/lv_obj.c` LVGL. Значение хранится только в `State::Checked`:
`checked()` читает этот бит, `set_checked(bool)` меняет его, сохраняя остальные
состояния. Программное изменение, включая прямой set_state, не отправляет
ValueChanged. Конструктор не выделяет память, начальное состояние — OFF.
Геометрию и стили задаёт приложение.

```cpp
sw->set_checked(true);
sw->add_event_handler<&Window::on_changed>(EventCode::ValueChanged, this);
```

При отпускании после нажатия без scrolling Switch снимает Pressed, меняет Checked
и отправляет ValueChanged с nullptr param **до прикладных Released callbacks**.
Отмена/PressLost, Disabled и scrolling не переключают значение. Нажатие удерживается
при выходе за границы, как PRESS_LOCK в LVGL; отпускание снаружи тоже переключает.
ValueChanged допускает удаление источника или родителя, включая вложенные события.
После базового on_event производный обработчик проверяет Event::stopped(), прежде
чем обращаться к членам. Для изменения из кода используйте set_checked, а не
синтетические события ввода: PointerInput передаёт себя в param,
KeyboardInput передаёт nullptr.

`SwitchOrientation::Auto` выбирает горизонталь при width >= height; также доступны
Horizontal и Vertical. В LTR горизонтальная ручка OFF находится слева, ON — справа;
вертикальная OFF снизу, ON сверху. Анимации нет.

Main — фон, Indicator — вся content-область с учётом Main border+padding,
Knob — ручка размером с поперечную сторону объекта. Индикатор рисуется в обоих
состояниях: приложение задаёт BgOpacity/цвет через Checked-селектор, как тема LVGL.
Положительный Knob padding расширяет ручку, отрицательный уменьшает её; значения
допустимы в обычном диапазоне координат. Чрезмерное уменьшение даёт пустую ручку.
Поддерживаются имеющиеся BgColor/BgOpacity/Radius и Border*, состояния Pressed,
Checked и Disabled. BorderPost относится к Main; границы частей рисуются сразу.

Switch использует существующие ext_draw_size/press lock и обычный scroll chain:
жест прокрутки передаётся подходящему родителю. Старую область ручки инвалидирует
деструктор; дочернее владение не изменено. Общий защищённый Object::draw_part
используется Slider и Switch без изменения алгоритма рисования частей.
В Python экспортируются обычный API и on_event/on_draw; native hooks закрыты.
Нет RTL, анимаций, тем, encoder, radio groups и отдельного механизма
checkable для всех Object. Остальные ограничения Draw сохраняются.

```sh
"$lacon_build_dir/switch_example" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/switch.py /path/to/font.ttf
```

Пример C++ показывает обе ориентации, Disabled, счётчик ValueChanged и программное
переключение без события. Python — Checked-стили и callback. Окно работает до
закрытия/Ctrl+Q; `--frames 30` ограничивает прогон.


## Клавиатура и focus groups

`Group` адаптирует lv_group.c: порядок добавления объектов, следующий/предыдущий
фокус, wrap (по умолчанию включён), freeze, пропуск Disabled и объектов со скрытыми
предками. Группа не владеет объектами и не выделяет память: членство хранится
интрузивно в Object. Один Object входит только в одну группу; add в другую группу
возвращает false, сначала нужен remove. Добавление само не отправляет событий.

```cpp
Group group;
group.add(*button);
group.add(*slider);
group.add(*sw);
group.focus_next();
SdlKeyboardInput keyboard(group);
SdlEventLoop events(window, &pointer, &keyboard);
```

Группа должна пережить KeyboardInput, а оба драйвера и окно — SdlEventLoop.
Удаление Object автоматически исключает его из группы и сбрасывает активное
нажатие. remove/clear/деструкторы не вызывают прикладные события; после удаления
фокуса следующий ввод выбирает следующего подходящего участника. Это адаптация
LVGL к существующему контракту Lacon «без диспетчеризации из деструкторов».
Обычная смена отправляет Defocused, затем Focused и обновляет Focused/FocusKey.
Callbacks могут удалять участников, в том числе выбранную цель; рекурсивная
смена фокуса отклоняется. Уничтожать саму группу/драйвер/loop во время callback нельзя.

Клавиатура и мышь используют одну группу. Нажатие мышью фокусирует участника без
FocusKey; клавиатурная навигация выставляет FocusKey. Смена устройства отменяет
незавершённое нажатие, чтобы последующее отпускание не дало лишнего Clicked.
При фокусировании элемент показывается в прокручиваемых предках: используется
логика scroll_area_into_view LVGL без animation/snap, с текущими ограничениями
диапазона scrolling. Группа не обязана совпадать с деревом или Display; приложение
отвечает за привязку клавиатуры к нужному окну и набору объектов.

`KeyboardInput` — базовый класс для драйверов с виртуальным деструктором и защищённым
конструктором. Вся keypad-обработка находится здесь; драйвер подаёт переходы через
защищённый `submit(uint32_t key, bool down)`. Повторный down повторяет команду,
Enter даёт Pressing, а отпускание Enter — Released/Clicked. Пример интерфейса
аппаратного драйвера:

```cpp
class BoardKeyboard : public lacon::KeyboardInput {
public:
    explicit BoardKeyboard(lacon::Group &group) noexcept : KeyboardInput(group) {}
    bool feed(lacon::Key key, bool down) noexcept {
        return submit(static_cast<uint32_t>(key), down);
    }
};
```

Опрос/системные события обеспечивает конкретный драйвер; submit вызывается в
основном потоке, не из IRQ. Один KeyboardInput на Group, второй имеет valid()==false.
cancel сбрасывает удержание и отправляет PressLost без Clicked.
EventCode::Key содержит заимствованный uint32_t в param; Event::key() возвращает
его значение (0 для остальных событий). Клавиатурные Pressed/Pressing/Released
имеют nullptr param; старый PointerInput сохраняет свой контракт.

SDL-драйвер не читает очередь самостоятельно. SdlEventLoop маршрутизирует
KEYDOWN/KEYUP и FOCUS_LOST по ID окна. Удержание/повторы берутся из SDL, потери
фокуса/закрытие отменяют нажатия. Управление:

- Tab / Shift+Tab, PageDown / PageUp — следующий/предыдущий участник;
- Enter / keypad Enter — Pressed, при отпускании Released и Clicked;
- стрелки, keypad +/- — Slider меняет значение на 1, Switch включает/выключает;
- Escape — Key и Cancel; Ctrl+Q или закрытие окна — выход;
- Home/End/Delete/Backspace и обычные ASCII keycodes передаются прикладному Key.

Как в keypad LVGL, отдельного encoder edit-mode нет: Tab перемещает фокус,
стрелки сразу управляют виджетом. Стрелки Slider/Switch отправляют ValueChanged
даже у предела/при уже установленном состоянии, сохраняя поведение LVGL.
Программные set_value/set_checked по-прежнему не отправляют событий.
Не добавлены encoder, long-press таймеры, text input/IME, Unicode-раскладка,
автоматическая глобальная default group, radio groups и система shortcuts.

Общий модуль примеров регистрирует Button/Slider/Switch в порядке дерева через
focusable(), задаёт видимый FocusKey-цвет и устанавливает начальный фокус.
Прикладная программа сама добавляет новые динамические контролы в Group;
Label/Image/контейнеры не включаются автоматически. Существующие Button, Slider,
Switch, Flex/Grid/Scroll/Rect работают с мышью и клавиатурой без отдельного примера.

Python получает Group, SdlKeyboardInput, Key-константы и Event.key(), включая
lifetime/close guards. Группа также не владеет Python-деревом; держите корень живым.
Возврат сырых указателей Object.group()/Group.focused() в Python пока закрыт;
для наблюдения используются события Focused/Defocused. Нативный базовый класс
драйвера предназначен для C++ конкретизаций, Python-overrides устройств не добавлены.
CMake теперь использует source DEPENDS для runtime.py: изменение Python-политик
действительно перегенерирует SWIG-обёртку.

## Dropdown

`Dropdown` адаптирует `lvgl/src/widgets/dropdown/lv_dropdown.c`: отдельный список
у корня экрана, предварительный выбор клавиатурой, выбор по координате строки,
ограничение размера доступным местом и открытие вверх при нехватке места снизу.
Текст — UTF-8 через FreeType; список использует существующие Label и scrolling.

`set_options("One\nTwo\nThree")` копирует строки. `nullptr`/пустая строка очищают
варианты, пустые строки между разделителями допустимы. `set_selected(index)`
меняет выбор без события; неверный индекс возвращает false. `selected()` и
`selected_text()` возвращают текущий, в том числе предварительный, выбор.
Буфер выбранной строки резервируется под самый длинный вариант при set_options:
перемещение выбора не требует аллокации текста. При отказе выделения памяти
set_options сохраняет старое состояние, включая открытый список.

Стрелки открывают список, следующие нажатия меняют выбор без wrap. Enter открывает
или подтверждает; Escape, Defocused и `close()` отменяют предварительное изменение.
`State::Checked` обозначает открытый список. Подтверждение клавиатурой посылает
ValueChanged при изменении выбора; выбор мышью — при каждом выборе строки, как
LVGL. Param — nullptr, результат доступен через selected(). Прокрутка не выбирает
строку. Обработчик может удалить Dropdown или родительское дерево.

`list()` лениво создаёт список и возвращает заимствованный `Object*`, либо nullptr
при отсутствии родителя/ошибке аллокации. Main задаёт фон, границу, padding и текст,
Selected — фон/границу/цвет и прозрачность выбранной строки, Scrollbar — полосу
прокрутки. Метрики всех строк одинаковы, берутся из Main списка; шрифт Dropdown
копируется в список при открытии. Внутренним Label, размерами, положением и
видимостью списка управляет Dropdown. Не изменяйте внутреннего ребёнка списка.

Список принадлежит корню дерева, но Dropdown также удаляет его при своём
уничтожении. Двусторонняя связь разрывается при удалении любой стороны: список
можно удалить раньше Dropdown, следующий list()/open() создаст его заново.
В Python полученная обёртка списка инвалидируется при native-удалении.
`set_font()` заимствует Font; в Python ресурс удерживается существующим runtime.
Открытие может выделять память, измерять шрифт и отправлять события прокрутки;
после их callbacks нельзя предполагать, что объект всё ещё существует.

Размещение вычисляется при open(). Закройте список перед перемещением, скрытием,
изменением размеров/текстовых метрик владельца или его предков. Для закрытия при
переходе к другим элементам используйте Group: Defocused закрывает список.
Щелчок по пустому фону без смены фокуса сам по себе список не закрывает.
Нет modal overlay, анимаций, RTL, encoder, custom symbols, add/remove отдельных
вариантов; индикатор раскрытия — обычные символы `v`/`^` из текущего FreeType-шрифта.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/dropdown" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/dropdown.py /path/to/font.ttf
```

Нужны прежние SDL/Python опции CMake. Для ограниченного прогона добавьте `--frames 30`.
C++ показывает выход списка за пределы маленького контейнера, scrolling,
открытие вверх и программный выбор; Python — тот же публичный API и callback.
Выход — закрытие окна или Ctrl+Q; Escape отменяет выбор.

## Textarea и SDL text input

`Textarea` — редактор UTF-8 (по умолчанию однострочный) по логике LVGL `lv_textarea.c`, позиции
символов из `lv_label.c`, UTF-8 из `lv_text.c`. Использует имеющиеся FreeType/text
tasks напрямую; отдельного внутреннего Label нет. Декодер,
ранее находившийся в draw_label.cpp, вынесен без изменения поведения renderer
в core/text.cpp; строгая проверка скаляров применяется только на границе редактирования
и текстового ввода. Ядро остаётся нешаблонным и без STL/исключений.

- `set_text()`, `add_text()`, `delete_char()` (Backspace), `delete_char_forward()`
  (Delete); `text()`, `length()`, `cursor_position()`, `set_cursor_position()`.
- Позиции считаются в Unicode-скалярах, не байтах или grapheme clusters.
  Позиция за концом, включая UINT32_MAX, ограничивается длиной текста.
- В однострочном режиме CR/LF отбрасываются; multiline нормализует CR/CRLF в LF.
  Невалидный UTF-8, остальные управляющие C0/C1 и DEL в строковом API
  отклоняются без изменения текста/курсора. Источник может быть подстрокой text().
- Изменения, в том числе программные, отправляют ValueChanged с nullptr, как в LVGL.
  Нет события при неизменном тексте. Обработчик может вложенно редактировать поле
  или удалить его/предка. Результат false означает ошибку до изменения либо
  уничтожение в callback; это не обещание отката уже отправленного изменения.
- Стрелки Left/Right, Home/End, Backspace/Delete управляют курсором/текстом.
  Enter отправляет Ready с nullptr в однострочном режиме, в multiline вставляет LF. Tab/Shift+Tab и Escape остаются у Group/keypad.
  Нажатие мышью устанавливает ближайшую позицию курсора.

Размеры задаются обычным Object API. Main задаёт padding, рамку, фон, TextFont,
TextColor, TextOpacity и неотрицательный TextLetterSpace. Текст выравнивается влево,
в multiline переносится существующим алгоритмом LVGL. `Part::Cursor` оформляет
прямоугольник текущего символа: ширина — advance без кернинга, высота — строка
шрифта Main; для конца текста и LF используется ширина пробела. Область расширяется
на Cursor padding, BorderWidth и половины TextLetterSpace Main, как в LVGL.
`Width`/`Height` части Cursor не участвуют в расчёте. Цвета и оформление не заданы
библиотекой: BgOpacity/BgColor дают блок, BorderWidth/BorderSide/BorderColor —
рамку, подчёркивание или вертикальную черту. Radius и opacity работают через
обычные draw tasks. При заливке или отличающемся TextColor символ рисуется поверх
курсора со стилем текста Cursor (в password — символ маски). Для прозрачной рамки
с тем же цветом повторной отрисовки символа нет. Отступы курсора могут заходить
в padding Main; отсечение выполняется по области объекта и внешнему clip.
Курсор виден у Focused, кроме Disabled. При выходе вправо текст смещается по правилу
LVGL с резервом высоты шрифта; расчёт при рисовании учитывает текущие размеры/стили.
Это внутреннее смещение текста, без Scroll событий и полосы прокрутки Object.
Шрифт заимствован; Python удерживает его существующим resource guard.

SDL_TEXTINPUT передаёт законченный текст через `KeyboardInput::submit_text()` в
Key-события с Unicode-скалярами. SDL_KEYDOWN больше не дублирует печатный ASCII.
Драйвер оборудования может подавать управляющие клавиши через submit(), а текст —
через submit_text(); буфер пакета остаётся живым/неизменным на время callbacks.
Пакет сначала проверяется, затем обработка останавливается при удалении/смене/
отключении фокуса: остаток не попадает в другое поле. Один пакет может вызвать
несколько ValueChanged; аллокация отдельного символа при отказе не меняет поле.
Slider/Switch понимают текстовые +/- вместо прежнего отображения SDL keypad +/-
в стрелки. SdlEventLoop фильтрует ID окна, включает text input при необходимости
и восстанавливает выключенное состояние при уничтожении. SDL_TEXTEDITING игнорируется:
поддержан только committed text, без отображения IME preedit.

Нет выделения, clipboard, placeholder, max-length/
accepted-chars фильтров, blink/таймеров, RTL, shaping или экранной Keyboard.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/textarea" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/textarea.py /path/to/font.ttf
```

Нужны прежние SDL/Python опции CMake. Оба примера используют общий SDL-модуль,
показывают короткую/длинную строку, курсор и ValueChanged/Ready. C++ также показывает
Disabled и программный сброс. Добавьте `--frames 30` для ограниченного прогона;
обычно окно работает до закрытия/Ctrl+Q.

### Multiline и password

`set_one_line(false)` включает перенос строк по ширине содержимого и явные LF.
Enter вставляет LF; Up/Down перемещают курсор между визуальными строками, сохраняя
желаемую горизонтальную позицию при проходе через короткие строки. Home/End,
как раньше и в LVGL, идут в начало/конец всего текста. Нажатие мышью учитывает
обе координаты и смещение видимой области. Курсор автоматически показывается
по вертикали; ручной wheel/drag scrolling собственного текста пока отложен.
Переносы/измерение берутся из того же text_line, что использует renderer; текущие
width, TextFont, TextLetterSpace и TextLineSpace учитываются при рисовании.
Возврат `set_one_line(true)` отклоняется, если в исходном тексте есть LF: сначала
явно замените/очистите его. Размеры объекта режим не меняет.

`set_password_mode(true)` немедленно маскирует каждый Unicode scalar символом `*`.
Исходный текст остаётся доступен через text(); это визуальная маска, не защищённое
хранилище. Оба режима независимы: multiline password переносит строку маски по
ширине, а исходные LF тоже становятся `*`, как при полном скрытии текста в LVGL.
Нет временного показа последнего введённого символа. Переключение режима не
отправляет ValueChanged; при отказе выделения маски состояние не меняется.
При редактировании оба буфера подготавливаются до замены текущего состояния.
`one_line()` и `password_mode()` доступны также в Python.

Примеры Textarea обновлены: многострочный текст, password, переходы фокуса и
навигация. Обработчик Ready не выводит исходный пароль в статусную строку.
Остальные возможности редактора перечислены отдельными задачами в TODO.md.

## Spinbox

`Spinbox : Textarea` адаптирует `lvgl/src/widgets/spinbox/lv_spinbox.c`. Хранит int32,
диапазон, формат и выбранный десятичный разряд. `set_digit_format(5, 2)` с value=-1234
показывает `-01.234`: десятичная точка — формат, арифметика остаётся целочисленной.
Знак показывается, если minimum < 0; ведущие нули сохраняются. Default: пять цифр,
-99999..99999, value=0, step=1, rollover=false. Проверяйте valid() после создания:
конструктор может не выделить текст, успешный value/range/format setter восстанавливает его.

API: value/minimum/maximum, set_value, set_range, set_digit_format, digit_count,
decimal_position, set_step/step, step_next/step_previous, increment/decrement,
set_rollover/rollover. Допустимы 1..10 цифр; decimal_position=0 скрывает точку,
иначе это число цифр перед точкой (меньше digit_count). Range должен помещаться
в текущий формат; уменьшение формата ограничивает range/value и уменьшает step.
Step — степень десяти, ограниченная форматом и величиной диапазона, минимум 1.
Для полного int32 сначала задайте десять цифр. Перевёрнутый range, нулевой/произвольный
step и неверный формат отклоняются. int64 промежуточные операции защищают
INT32_MIN/MAX от переполнения.

Left/Right выбирают более старший/младший разряд; Up/Down и +/- меняют значение.
Home/End выбирают крайние доступные разряды; Enter посылает Ready. Нажатие мышью
устанавливает курсор средствами Textarea, отпускание без scrolling выбирает разряд
с пропуском знака/точки. Кнопки +/- в примере вызывают increment/decrement.
Сохранено правило LVGL при пересечении нуля: -3 + 10 → 3, 3 - 10 → -3.
Rollover срабатывает при следующем шаге из уже достигнутого конца диапазона;
до этого значение ограничивается границей.

Число, текст, формат и курсор обновляются до ValueChanged (nullptr), включая
программные изменения числа. Смена шага/формата без изменения числа события не
посылает. False означает неверный параметр, отказ аллокации до изменения состояния
либо удаление в callback; после dispatch нет доступа к полям уничтоженного объекта.

Свободный текст, multiline и password для Spinbox закрыты также через Textarea* и
Python: небольшой protected virtual text_editable запрещает соответствующие setters.
Protected set_text_silent позволяет числовому производному классу обновить текст
без промежуточного события. Эти native hooks не экспортируются в Python.
Стили Main/Cursor, рисование и удержание Font наследуются от Textarea.
Encoder, свободный ввод/парсинг числа, long-press repeat и анимации пока не добавлены.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/spinbox" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/spinbox.py /path/to/font.ttf
```

Прежние SDL/Python опции CMake; `--frames 30` ограничивает прогон, обычно окно работает
до закрытия/Ctrl+Q. Оба примера показывают signed decimal и unsigned range с rollover.

## Table

`Table` адаптирует `lvgl/src/widgets/table/lv_table.c/.h`: массив указателей на
ячейки, ширины столбцов, расчёт высоты строк по тексту, merge-right/crop,
рисование и выбор с прокруткой. Ячейки не являются дочерними Object.
По умолчанию таблица пустая, новые столбцы имеют ширину 100 px, ввод прокрутки
разрешён по обеим осям. Для текста требуется `Font` (FreeType или растровые таблицы).

- `set_dimensions(rows, columns)`, `set_row_count`, `set_column_count`,
  `set_column_width`; getters `row_count`, `column_count`, `column_width`, `row_height`.
- `set_cell_value(row, column, text)` копирует UTF-8 и при необходимости расширяет
  таблицу; `cell_value` возвращает borrowed текст, для пустой/несуществующей ячейки `""`.
- `set_cell_control` добавляет флаги `TableCellControl::MergeRight`, `TextCrop`,
  `Custom1..Custom4`; `clear_cell_control` снимает, `has_cell_control` проверяет.
  Объединение действует вправо цепочкой; скрытые им ячейки сохраняют данные.
- `set_selected_cell(row, column)` выбирает ячейку и синхронно показывает её в
  видимой области. Это имя сохранено из LVGL 9.5, где такой метод уже существует.
  Повторный выбор тоже восстанавливает видимость после ручной прокрутки.
  Для ячейки больше viewport показывается её начало. Выбор покрытого столбца
  нормализуется к началу объединения; неверные индексы отклоняются.
- `selected_row`, `selected_column`, `clear_selected_cell` и `table_cell_none`.
  Выбор сохраняется после отпускания мыши. Стрелки перемещают выбор, Left/Right
  переходят между строками и пропускают объединённые столбцы; drag не выбирает ячейку.
  Программная смена выбора, стрелки и активация мышью/Enter отправляют
  `ValueChanged(nullptr)`. Повторный программный выбор и очистка — без события.

Размер Object задаёт viewport; `size_content` по каждой оси позволяет подогнать
его к таблице. Используются существующие `scroll_to`, drag/wheel, Scroll-события и
`Part::Scrollbar`. В Object добавлен небольшой protected hook собственного размера
прокрутки; остальные виджеты сохраняют прежнее поведение. Таблица вычитает offsets
при рисовании/hit-test. Изменение размеров/стилей перечитывается при измерении;
после изменения shared Style вызывайте invalidate(), как для других Object.

**Стили ячеек.** Shared/local стили Object с селектором `Part::Items` задают общие
параметры. `set_cell_style(row, column, property, value)` и `remove_cell_style`
задают индивидуальные переопределения; они сильнее общих свойств во всех состояниях.
Поддержаны padding, text font/color/opacity/align/spacing, background color/opacity,
border width/color/sides/opacity, radius, opacity и min/max height. Реализация
использует существующий renderer, поэтому сохранённые свойства теней, градиентов,
декораций текста и прочих ещё отсутствующих механизмов не начинают рисоваться.
`set_font` задаёт общий шрифт, `set_cell_font` — индивидуальный; оба borrowed в C++.
Высота строки — максимум высот текста с отступами; `TextCrop` оставляет одну высоту
шрифта, отключает перенос и обрезает вывод. Геометрия использует Default-состояние,
чтобы выбор не менял высоту строк. Выбранная ячейка дополнительно имеет Checked,
Focused/FocusKey/Edited от таблицы; Pressed показывает нажатие, Disabled — всю таблицу.
Для стабильной подсветки выбора задайте Items + Checked.

**Данные и рисование.** В C++ `set_cell_user_data(row, column, void*, deleter)`
заимствует данные без deleter; с deleter передаёт владение при успешном вызове.
Deleter вызывается при замене, удалении ячейки/таблицы, может только освободить
данные и не должен обращаться к дереву/таблице, посылать события или бросать исключения.
Это заменяет обязательный `lv_free` на явный C++ контракт. `cell_user_data` не передаёт
владение. Текст, флаги, данные и локальный стиль сохраняются независимо друг от друга.

Виртуальный `on_draw_cell(Layer&, row, column, Area bounds)` вызывается для видимых
ячеек, один раз на объединение. Вызовите базовый `Table::on_draw_cell`, затем добавьте
свои примитивы, либо полностью замените рисование. Доступны `cell_style_value`,
`cell_user_data`, custom-флаги и `cell_area` (абсолютный прямоугольник). Как и для
on_draw, запрещены события, изменение дерева/стилей и удаление при рисовании.

Python получает API из того же заголовка, включая наследование и on_draw_cell.
`bounds` — самостоятельная копия; `Layer` действует только до конца callback.
Шрифты удерживаются до удаления native Table. `set_cell_user_data` в Python хранит
произвольный Python-объект в runtime по времени жизни таблицы и координатам ячейки;
это Python-данные, не доступ к native `void*`. Они освобождаются при замене, уменьшении
таблицы через Python API и на Python-границе после native deletion. C++ deleter и
указательные свойства стиля в Python не экспортируются. Завершение C++ деструктора
не вызывает Python finalizers.

False у `set_selected_cell` означает неверные параметры/геометрию, конфликт
прокрутки или удаление из callback. После потенциального удаления к объекту
обращаться нельзя. Вложенный выбор из ValueChanged/ScrollEnd разрешён; новое значение
имеет приоритет, устаревшее внешнее уведомление подавляется. Из ScrollBegin/Scroll
выбор отклоняется до изменения состояния по существующему контракту scroll reentry.
Resize подготавливает массивы до замены и сохраняет исходную таблицу при отказе.
Cell setters сохраняют прежние данные при отказе, но расширение таблицы/создание
пустой ячейки может уже завершиться до отказа аллокации локального свойства.
Удаление выбранной ячейки очищает выбор без события.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/table" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/table.py /path/to/font.ttf
```

Прежние опции `LACON_BUILD_SDL_EXAMPLE` и `LACON_BUILD_PYTHON`. Оба примера показывают
merge/crop, индивидуальные отступы, данные ячеек, custom drawing и кнопку перехода
к последней/первой ячейке. `--frames 30` ограничивает прогон. RTL/Bidi, encoder,
анимированная прокрутка, объединение строк и редактирование текста ячейки не входят
в этот блок.

## Экранная Keyboard

В подключённой LVGL пользовательские раскладки поддерживаются через
`lv_keyboard_set_map(kb, mode, map, ctrl_map)` и `LV_KEYBOARD_MODE_USER_1..USER_4`.
Они сосуществуют с `TEXT_LOWER`, `TEXT_UPPER`, `SPECIAL` и `NUMBER`.
Стандартный callback знает переходы между встроенными режимами; переход к своему
USER-режиму задаёт приложение. Источники: `lvgl/src/widgets/keyboard/lv_keyboard.h/.c`
и `lvgl/src/widgets/buttonmatrix/lv_buttonmatrix.c`.

Lacon `Keyboard` сохраняет эти восемь режимов (`KeyboardMode`) и геометрию
Buttonmatrix: равные по высоте строки, относительные ширины клавиш 1..15,
Main padding и PadRow/PadColumn, hit-test, навигацию и стили Items. Отдельные
Button/Label на каждую клавишу не создаются. Английские lower/upper, знаки и цифровой
блок используют статические карты; конструктор Keyboard не выделяет память.

Пользовательскую карту описывает небольшой `KeyboardMap`, владеющий UTF-8 подписями:

```cpp
lacon::KeyboardMap ru;
ru.add_key("й");
ru.add_key("ц");
ru.add_key("у");
ru.new_row();
ru.add_key("EN", 2, lacon::KeyboardAction::ChangeMode, lacon::KeyboardMode::TextLower);
ru.add_key("1#", 2, lacon::KeyboardAction::ChangeMode, lacon::KeyboardMode::Special);
ru.add_key(" ", 6);
ru.add_key("Удалить", 3, lacon::KeyboardAction::Backspace);
keyboard.set_map(lacon::KeyboardMode::User1, ru);
keyboard.set_mode(lacon::KeyboardMode::User1);
```

Проверяйте bool результатов (в примере выше проверки опущены для краткости).
`new_row()` отделяет строки и отвергает пустую строку; предел — 32 строки / 1024 клавиши.
`add_key(text, width, action, target_mode, control)` копирует подпись, проверяет UTF-8
и сохраняет старую карту при отказе. `KeyboardControl` поддерживает Hidden, Disabled
и Checked; скрытая клавиша сохраняет место в строке. В `set_map` карта копируется
целиком до замены: builder можно сразу удалить/изменить, ошибка оставляет старую
раскладку. Карты принадлежат конкретной Keyboard, не являются глобальной настройкой.
`reset_map(mode)` восстанавливает встроенную карту либо освобождает USER-слот;
при удалении активного USER выбирается TextLower. `has_map` проверяет доступность.

Подпись и `KeyboardAction` независимы: Text вставляет всю строку, Backspace/Delete
удаляют символ, Left/Right двигают курсор, Enter вставляет LF в multiline либо
посылает Ready однострочному полю. Ready/Cancel сначала идут клавиатуре, затем её
текущему полю; скрытие клавиатуры остаётся решением приложения. ToggleSign сохраняет
семантику цифровой карты LVGL: добавить '-', либо заменить ведущие '+'/'-'.
ChangeMode выбирает указанный режим; NextLayout (встроенная кнопка Lang) перебирает
TextLower и настроенные User1..User4. Установка своей upper-карты и переключателя
регистра выполняется теми же методами; зарезервированных текстовых подписей нет.

`set_textarea(Textarea*)` связывает клавиатуру с полем, `nullptr` отключает её.
Связь невладеющая; поле при уничтожении отсоединяет все связанные клавиатуры.
Удаление клавиатуры снимает только её связь. Это небольшой интрузивный список в
Textarea, без глобального реестра, очереди удаления или конфликта с Python lifetime
observer. Binding не меняет Group focus; приложение может выбирать поле из его
Focused callback. Нажатие Keyboard не забирает фокус редактора (адаптация LVGL
CLICK_FOCUSABLE). Tab может отдельно сфокусировать клавиатуру для управления
стрелками и Enter. Поле с Disabled не редактируется.

Активация всех клавиш происходит на отпускании без scrolling — режим click-trigger
Buttonmatrix. `activate_button(index)` позволяет выполнить то же действие программно:
ValueChanged вызывает стандартное действие в `on_event`, затем прикладные callbacks.
False означает неверную/недоступную клавишу, отказ редактирования/аллокации либо
удаление клавиатуры или поля из callback; после возможного удаления нельзя обращаться
к объекту. ValueChanged param служебный: используйте activate_button, не отправляйте
его вручную с произвольным указателем. `selected_button`, `button_count`, `button_text`
и `button_area` позволяют анализировать текущую карту; смена карты сбрасывает выбор.
Замена карты при удерживаемой клавише отменяет нажатие до следующего Pressed.

Стили: Main — панель и gaps; Items — фон, граница/radius, текст/шрифт/opacity и
внутренние отступы. Подписи центрируются и обрезаются по клавише. Checked выделяет
функциональные кнопки, Pressed — нажатую, FocusKey — выбранную с клавиатуры;
Disabled поддержан как для виджета, так и для отдельных клавиш. `set_font` заимствует
FreeType Font. Символьный шрифт LVGL не требуется: Back/Enter/Left/Right/OK — обычные
подписи, которые можно заменить в своей карте.

Python получает тот же KeyboardMap/add_key/new_row/set_map API из заголовков.
Карта копируется, Font удерживается до удаления Keyboard; target остаётся невладеющим.
`textarea()` возвращает проверяемую alias-ссылку, удерживающую реальный Python-корень
поля, даже если клавиатура находится в другом дереве. on_event/on_draw и ограничения
на мутации при рисовании работают так же, как у других виджетов.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/keyboard" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/keyboard.py /path/to/font.ttf
```

Нужны прежние `LACON_BUILD_SDL_EXAMPLE` / `LACON_BUILD_PYTHON`. Примеры C++/Python
показывают два поля (one-line/multiline), английский, русскую пользовательскую карту,
цифры/знаки и Ready/Cancel. `--frames` ограничивает прогон; обычно окно работает до
закрытия/Ctrl+Q. Popovers, long-press/autorepeat, RTL/Bidi и encoder пока не реализованы;
универсальный Buttonmatrix как отдельный виджет в этот блок не входит.

## Градиенты

`core/gradient.hpp`: `Gradient` — описание по модели LVGL, без аллокаций, до восьми
упорядоченных `GradientStop` с позицией 0..255, RGB-цветом и opacity. Повторяющиеся
позиции допустимы; одна точка даёт постоянный цвет. `add_stop()` возвращает false
при нарушении порядка или превышении лимита, сохраняя прежнее описание.

Поддержаны горизонтальный/вертикальный, произвольный линейный, радиальный между
двумя окружностями и конический градиенты. Сохранены интерполяция и fixed-point
формулы LVGL, режимы Pad/Repeat/Reflect для сложных градиентов. `set_radial(center,
extent)` задаёт конечную окружность точкой на ней; `set_focal(center, extent)` после
него меняет начальную окружность. Конические углы задаются в целых градусах,
по часовой стрелке от направления вправо; равные углы означают полный оборот.

Координаты относительно **полной закрашиваемой области**, в пикселях либо
`percent()` от её ширины/высоты. Clipping не сдвигает градиент. Для сложных
градиентов размеры области ограничены 16383, разрешённые локальные координаты —
−16383..16383, радиусы — 32767. Это проверяемая область fixed-point вычислений;
абсолютное положение остаётся в обычном диапазоне координат Lacon. Нулевой конечный
радиус, совпадающие окружности, неверные режимы и отсутствие stops у включённого
градиента отклоняются `Layer::fill()` без добавления задачи. Совпадающие концы
линейного градиента дают начальный цвет, как в LVGL.

`Object::set_gradient(const Gradient*, selector)`, `Style::set_gradient()` и
`Table::set_cell_gradient()` сохраняют **невладеющий указатель**. Описание должно
пережить все использующие его стили/объекты; изменение разделяемого описания требует
`invalidate()` затронутого дерева. Полное описание имеет приоритет над свойствами
`BgGradientDirection`, `BgColor/BgGradientColor`, `BgMainStop/BgGradientStop` и
`BgMainOpacity/BgGradientOpacity`. Без полного описания эти свойства задают
двухцветный горизонтальный/вертикальный градиент; `nullptr` или отключённое
описание возвращает этот путь. BgOpacity и общая Opacity действуют дополнительно.
Поддержка подключена к Main, другим рисуемым частям, Scrollbar, Keyboard Items и
ячейкам Table, включая их локальные стили.

`FillDescriptor::gradient` хранит **копию**, как и draw task. В Python для этого
есть `fill.set_gradient(value)` и возвращающий копию `fill.get_gradient()`.
Python автоматически удерживает Gradient, связанный с Object/Table, до уничтожения
нативного объекта, а связанный со Style — до `Style.close()`. Удержание
консервативное, включая заменённые описания и неудачные сеттеры; `Gradient.close()`
при живых заёмщиках запрещён. Мутации разделяемых ресурсов внутри `on_draw` также
запрещены; заранее настроенное описание можно копировать в fill при рисовании.

Renderer использует существующие clipping, AA4-маски скруглений и смешивание в
RGB888/XRGB8888/ARGB8888. Сложные градиенты используют LUT из 256 цветов, осевые —
исходный масштаб области LVGL; горизонтальная видимая строка рассчитывается один
раз. Временная строка цветов выделяется при рендеринге; отказ возвращается через
render/Display retry. Общего кеша, dithering, градиентов текста/линий и групповых
слоёв этот блок не добавляет.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/gradient" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/gradient.py /path/to/font.ttf
```

Нужны прежние `LACON_BUILD_SDL_EXAMPLE` / `LACON_BUILD_PYTHON`, новых зависимостей нет.
C++-сцена показывает все направления, stops/opacity, clipping, состояния и shared
Style; Python — разделяемые/локальные стили и копируемый draw descriptor в override.
Click/Enter меняет разделяемый градиент; `--frames` ограничивает прогон.

## Наклонные линии

`Layer::line(LineDescriptor)` поддерживает сплошные отрезки любого направления.
Наклонные линии используют коррекцию толщины и четыре сглаженные линейные маски
LVGL: две боковые и две перпендикулярные на торцах. Горизонтальные/вертикальные
линии сохраняют прежние правила границ и быстрый путь. Совпадающие концы и нулевая
толщина ничего не рисуют. Цвет, opacity и clipping работают в RGB888, XRGB8888 и
straight-alpha ARGB8888; дескриптор копируется в задачу.

Для диагоналей допустим размах до 65535 пикселей по каждой оси и толщина до 32767.
Абсолютные точки и расширенные границы рисунка должны помещаться в диапазон
координат Lacon. Промежуточные расчёты масок расширены до 64 бит; сохранена
fixed-point точность LVGL. Неверные параметры возвращают false без изменения
очереди. При рендеринге выделяется одна строка покрытия полной растровой ширины отрезка; её ошибка
аллокации передаётся через render/Display retry. Новой публичной системы масок нет. Постоянная ширина расчёта маски устраняет
зависимость округлённых ранних проверок LVGL от границ частичной перерисовки;
смешивание ограничено видимым clip.

`Layer::polyline(points, count, descriptor)` рисует соседние пары точек одной
задачей, как массив точек LVGL. Цвет, толщина и opacity общие; `start/end`
дескриптора игнорируются. Массив копируется, поэтому его можно изменить или
освободить сразу после вызова. Неверные параметры или отказ аллокации оставляют
очередь без изменений; пустой массив ничего не рисует. `nullptr` допустим только
при нулевом count. Ограничения координат проверяются для каждого отрезка.

Растеризация остаётся поотрезковой: специальных joins и общей маски ломаной нет;
полупрозрачные пересечения смешиваются повторно, как отдельные линии LVGL.
Каждая диагональ по-прежнему выделяет строку маски. Пунктир и круглые окончания
не включены. Новый метод доступен в C++; Python-пример сохраняет отдельные `line()`.

```sh
cmake --build "$lacon_build_dir" -j2
"$lacon_build_dir/lines" /path/to/font.ttf
PYTHONPATH="$lacon_build_dir/python" python3 examples/python/lines.py /path/to/font.ttf
```

Используются прежние SDL/Python опции CMake. Примеры показывают углы, толщину,
порядок концов, clipping и переключение opacity кнопкой (мышь или Enter).
`--frames` ограничивает запуск. Python использует существующий LineDescriptor
через on_draw; отдельных Python-обёрток для новых функций не потребовалось.

## Дополнительные прикладные виджеты

Опциональная цель `lacon_extra` содержит `lacon::Spectrum` из Brass: спектр из
массива dB, заполнение, peak hold/decay и сдвиг истории пиков. Исходники находятся
в `extra/widgets`, а анимированный SDL-пример — в `extra/examples/spectrum`.
Подключение, лицензия и запуск описаны в [extra/README.md](extra/README.md).

В той же цели доступен `lacon::Waterfall`: двойной кольцевой буфер XRGB8888,
палитра из Gradient и сдвиг истории при перестройке. SDL-пример — `waterfall`;
команды сборки и контракт данных также приведены в `extra/README.md`.


## Таймеры

`src/core/timer.hpp`: `TimerScheduler` — невладеющий список, `Timer` — RAII-регистрация.
Основа — LVGL 9.5 `lv_timer.c` и unsigned elapsed time из `lv_tick.c`.
Планировщик заимствует функцию `uint32_t ticks(void *context)` с монотонными
миллисекундами modulo 2^32. Источник времени не должен менять таймеры или вызывать
обработчики. SDL не требуется ядру; пример передаёт `SDL_GetTicks()`.

Приложение владеет таймерами (стек, поля классов или явное динамическое выделение).
Планировщик должен пережить все свои таймеры и вызовы `handle()`. Конструктор
таймера принимает планировщик, период, callback `void(Timer &, void *)` и context;
он сразу регистрирует активный таймер с первым вызовом через заданный период.
Регистрация, обработка и уничтожение не выделяют память. Деструктор снимает
регистрацию без callback. Контекст заимствован; для таймера-поля время жизни
receiver обычно обеспечивается самим владельцем. Удаление независимого receiver
требует заранее остановить/уничтожить таймер или заменить callback/context.
Копирование и перемещение обоих классов запрещены.

`handle()` вызывается в основном цикле после обработки ввода и до refresh.
Callbacks выполняются последовательно, начиная с последнего созданного таймера.
Возвращается задержка до ближайшего активного таймера; `no_timer_ready` означает
отсутствие активных таймеров (такой же результат возможен для периода UINT32_MAX).
Это снимок: изменения таймеров после возврата требуют нового вызова `handle()`.
Функция не ждёт и не выполняет refresh; точность ограничена частотой вызова и
длительностью callbacks. Пропущенные периоды не догоняются: last_run устанавливается
перед callback, как в LVGL. Разность времени корректна при одном переходе через
UINT32_MAX, если интервал меньше 2^32 мс; после более долгой остановки нужен reset.

- `pause()/resume()` не сбрасывают время; просроченный таймер после resume готов сразу.
- `set_period()` сохраняет last_run. Период 0 готов на каждом обычном проходе списка.
- `ready()` делает таймер готовым, `reset()` начинает период заново. Оба сохраняют
  pause и repeat count. Готовность хранится явно, чтобы не теряться при переполнении
  выражения `now - period - 1` для предельного периода.
- `set_repeat_count(-1)` — бесконечно (default), `1` — один вызов, `0` — без вызовов.
  Значения ниже -1 отклоняются. Счётчик уменьшается до callback; после исчерпания
  таймер приостанавливается при обработке. Изменение счётчика само по себе не resume.
  Для повторного запуска: задать count, reset, resume. Автоудаления нет — используется
  поведение LVGL с отключённым auto_delete. Null callback допустим и расходует повторы.

Callback может изменить, создать или удалить таймеры, в том числе себя либо своего
владельца. После удаления нельзя обращаться к уничтоженным объектам. При изменении
списка обход начинается заново; после удаления обработчик не читает прежний таймер.
Как в LVGL, бесконечное создание готовых таймеров или повторная готовность при каждом
перезапуске обхода могут не дать `handle()` завершиться. Рекурсивный `handle()` того же
планировщика не исполняет callbacks и возвращает 1. Все операции однопоточные,
callbacks не выбрасывают исключений; уничтожать планировщик из callback запрещено.
Таймеры не связаны с Object автоматически. Анимации, async/deferred calls,
Python bindings, потоковый/IRQ tick counter, idle statistics и wakeup hooks не добавлены.

SDL-пример использует существующий общий цикл из `examples/common/`:

```sh
cmake -S . -B build -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build
./build/timers /path/to/font.ttf
# Ограниченный прогон:
SDL_VIDEODRIVER=dummy ./build/timers /path/to/font.ttf --frames 360
```

В окне видны импульсы каждые 250 мс и пять вызовов с периодом 1 с; кнопки управляют
pause/resume, ready, reset и повторным запуском конечного таймера. Закрытие окна
или Ctrl+Q завершает общий цикл; Escape используется клавиатурой для Cancel.


## Растровые шрифты LVGL

`font/bitmap_font.hpp` описывает таблицы формата LVGL `fmt_txt` нативными C++
структурами. `Font font(data)` принимает `const BitmapFontData &`; остальные
потребители (`Label`, `Textarea`, таблицы, стили и draw tasks) используют прежний
`Font`. Растровые данные не масштабируются: размер задан при генерации шрифта.

Поддержаны четыре cmap (`Format0Tiny/Full`, `SparseTiny/Full`), парный кернинг с
8/16-битными ID и классовый кернинг, advance/scale в fixed-point LVGL. Plain
bitmap: 1/2/4/8 bpp, непрерывная битовая упаковка либо выравнивание строк
0/1/4/8/16/32/64 байта. Compressed: 2/3/4 bpp, RLE с XOR-prefilter или без него.
Все варианты преобразуются в A8 для существующего software renderer; пороги,
clipping, opacity и baseline не меняются. Неизвестный символ пропускается с нулевой
шириной, как LVGL без placeholders. Tab использует двойной advance пробела;
остальные управляющие символы имеют нулевые метрики. Отрицательный итоговый
advance отклоняется; обычные таблицы конвертера должны давать неотрицательный шаг.

`BitmapFontData` и все массивы заимствуются и должны оставаться неизменными
до уничтожения `Font`. Приложение гарантирует реальные длины массивов, указанные
в описании. Glyph 0 зарезервирован, bitmap_index возрастают нестрого; размер
данных глифа ограничен следующим индексом или общим bitmap_size для последнего.
Конструктор проверяет метаданные, выделяет один буфер для максимального глифа
(A8 плюс две строки для compressed) и сообщает отказ через `valid()`. Вызовы
`glyph()`, включая распаковку, больше не выделяют память. Обрезанный compressed
поток даёт false из `glyph()` без изменения выходного Glyph; прежняя borrowed
маска после нового вызова уже недействительна. Запрос метрик не распаковывает
bitmap. Срок жизни маски, однотредность и срок жизни самого Font относительно
виджетов/задач остаются прежними.

Чтобы перенести шрифт, сгенерированный `lv_font_conv`, сохраните байты bitmap,
метрики, cmap и кернинг; замените объявления LVGL нативными структурами:
`BitmapGlyph`, `FontCmap`, `FontKernPairs`/`FontKernClasses`. В `BitmapFontData`
явно задаются размеры массивов, line_height/base_line и формат. Пример
`examples/bitmap_font/montserrat_28.cpp` показывает эту адаптацию. Это поддержка
табличного формата, а не ABI-совместимость с `lv_font_t`: оригинальные LVGL
заголовки, callbacks и линковка не нужны. Загрузчик .bin, fallback, subpixel,
font manager и Python-доступ к сырым таблицам не добавлены. FreeType остаётся
зависимостью общей сборки; этот конструктор его не инициализирует.

В библиотеке нет встроенных шрифтов. Единственный демонстрационный шрифт —
`lv_font_montserrat_28_compressed.c` из поставки LVGL 9.5 — включён только в
executable `bitmap_font`. Bitmap, cmap, метрики и кернинг сохранены; рядом находятся
лицензии Montserrat и Font Awesome 5. Пример показывает текст, значки, wrap/clip и
переключение opacity без внешнего TTF-файла:

```sh
cmake -S . -B build -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build
./build/bitmap_font
SDL_VIDEODRIVER=dummy ./build/bitmap_font --frames 30
```


## Сборка без FreeType и PNG

Независимые опции `LACON_USE_FREETYPE` и `LACON_USE_PNG` по умолчанию включены.
При OFF соответствующий пакет не ищется и не линкуется. При ON отсутствие
development-пакета остаётся ошибкой конфигурации, без неявного отключения функций.

```sh
cmake -S . -B build-minimal -DLACON_USE_FREETYPE=OFF -DLACON_USE_PNG=OFF
cmake --build build-minimal -j2
```

В таком варианте остаются bitmap Font, Label и остальные виджеты, DrawBuffer,
изображения из памяти и renderer. Файловый `Font(path, size)` всегда имеет
`valid() == false`; `load_png()`/`decode_png()` возвращают `nullptr`. Публичный API
сохранён, Python-модуль можно собирать с любым сочетанием опций. Python bitmap API
по-прежнему не реализован. Цель `lacon` передаёт потребителям определения
`LACON_USE_FREETYPE=0/1` и `LACON_USE_PNG=0/1` для условного прикладного кода.

CMake не добавляет примеры с обязательной отключённой возможностью: `label` и
TTF-зависимые SDL/extra-примеры требуют FreeType, `png` — PNG, `button` — оба.
Сами библиотеки `lacon_sdl` и `lacon_extra` остаются доступны. Простой `sdl_example`
работает без шрифта, а `bitmap_font` использует встроенные таблицы:

```sh
cmake -S . -B build-minimal -DLACON_USE_FREETYPE=OFF -DLACON_USE_PNG=OFF \
    -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-minimal -j2
./build-minimal/bitmap_font --frames 120
```

SDL2 остаётся отдельной зависимостью только при включении SDL. Выключение PNG
отключает зависимость Lacon от libpng/zlib; сторонние библиотеки могут иметь
собственные транзитивные зависимости.

## Partial Display

Прежний `Display(root, buffer, output)` сохраняет direct-режим: размер экрана
равен размеру буфера, пиксели хранятся в полном framebuffer. Новая перегрузка
задаёт экран независимо от размеров буфера:

```cpp
DrawBuffer buffer;
// Проверять результаты allocate/set_size/valid/refresh в приложении.
buffer.allocate(280, 39, render_target_format());
root.set_size(840, 460);
Display display(root, buffer, output, Size {840, 460});
```

Это partial-режим LVGL: каждую повреждённую область рисуем полосами, высота которых
равна `capacity / (dirty_width * bytes_per_pixel)`, с ограничением остатком области.
В примере 43 680 байт вмещают 13 строк экрана 840 пикселей; последняя полоса короче.
Узкие повреждения используют больше строк. Хранилище должно вмещать хотя бы одну
полную строку экрана; меньшая ёмкость или неверный размер экрана дают `!valid()`.
Положительные размеры экрана ограничены coord_max. Размер корневого Object задаёт
приложение — Display не изменяет геометрию дерева.

Метаданные переданного DrawBuffer (width/height/stride) не меняются. В partial
его память используется как scratch с плотно упакованными строками текущей области.
Сохранённого полного кадра в этом буфере нет. Метод `partial()` сообщает режим,
`bounds()` — область экрана. Владение деревом, буфером и output не меняется.

**Изменение интерфейса драйвера вывода:** переопределение теперь имеет сигнатуру

```cpp
bool flush(const Area &area, const DrawBuffer &buffer,
           Point buffer_origin) noexcept override;
```

`area` задаётся в экранных координатах, `buffer_origin` — экранная координата
пикселя `(0,0)` буфера. Начало передаваемых пикселей:
`buffer.pixel(area.x1 - buffer_origin.x, area.y1 - buffer_origin.y)`;
следующие строки находятся через `buffer.stride()` байт. В direct origin=(0,0),
в partial origin совпадает с левым верхним углом полосы. Драйвер должен завершить
чтение/копирование до возврата: память используется следующей полосой. Ссылки на
буфер/область сохранять нельзя. SDL обновлён для обоих режимов; present вызывается
один раз после успешного refresh, а не после каждой полосы.

on_draw может вызываться несколько раз за refresh, поэтому не должен менять
состояние сцены. Координаты примитивов остаются абсолютными. Ошибка draw/flush
оставляет полный экран на повторный refresh; уже выведенные полосы не откатываются.
Инвалидация из flush сохраняется на следующий refresh; вложенный refresh запрещён.
Async/DMA, двойная буферизация, горизонтальное разбиение и rotation не добавлены.

Новый SDL-пример использует встроенный bitmap font и работает без FreeType/PNG:

```sh
cmake -S . -B build-minimal -DLACON_USE_FREETYPE=OFF -DLACON_USE_PNG=OFF \
    -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-minimal -j2
./build-minimal/partial_display
./build-minimal/partial_display --frames 120
```

Та же перегрузка доступна из Python через `Display(root, buffer, output, size)`;
`size` — объект `Size` с заполненными width/height. Правила удержания ресурсов прежние.

## Выбор формата render target

По умолчанию `LACON_RENDER_TARGET=RGB888`: сохранены назначения RGB888,
XRGB8888 и straight-alpha ARGB8888. Для 16-битного устройства:

```sh
cmake -S . -B build-rgb565 -DLACON_RENDER_TARGET=RGB565 -DLACON_BUILD_SDL_EXAMPLE=ON
cmake --build build-rgb565 -j
./build-rgb565/partial_display
```

`LACON_USE_FREETYPE=OFF` и `LACON_USE_PNG=OFF` можно сочетать с любым target;
`partial_display` использует встроенный bitmap font и работает без них.

В библиотеку входит только выбранная реализация смешивания. Общие draw tasks,
маски, линии, текст и градиенты используют её без виртуального вызова.
В RGB565-конфигурации `Layer`/`Display` отвергают другие форматы назначения.
`DrawBuffer` по-прежнему может хранить все объявленные форматы.

```cpp
DrawBuffer buffer;
if (!buffer.allocate(width, height, render_target_format()))
    return false;
```

`render_target_format()` из `draw/draw.hpp` возвращает RGB565 либо XRGB8888
(предпочтительный формат семейства RGB888). `render_target_supported(format)`
проверяет допустимость назначения. Эти функции доступны и в Python.
SDL-примеры выбирают формат автоматически; RGB565 загружается в SDL-текстуру
без промежуточного полноэкранного буфера Lacon.

RGB565 хранится как native-endian 16-битное слово, без перестановки байтов.
Сохранены округления LVGL для solid/A8 и RGB/ARGB-изображений; dithering,
SIMD и alpha-канал назначения не добавлены. Источники Image остаются
RGB888/XRGB8888/straight-alpha ARGB8888 независимо от render target:
PNG декодируется в ARGB8888 и смешивается непосредственно в RGB565.
RGB565 как формат изображения-источника пока не поддержан.

Прежние консольные примеры `draw`, `display`, `image`, `label`, `png` проверяют
конкретные 24/32-битные значения и собираются только с RGB888.
Визуальные SDL-примеры работают в обеих конфигурациях.
