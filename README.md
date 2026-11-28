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

Для сборки теперь требуется FreeType development package (например, `libfreetype6-dev`).
CMake находит системную библиотеку через `find_package(Freetype REQUIRED)`;
исходники FreeType и шрифты в репозиторий не копируются. Проверено с FreeType 2.10.4.
Оригинальный bitmap-формат LVGL не поддерживается.

`Font(font_path, 24)` владеет FreeType face фиксированного размера; после создания
нужно проверить `valid()`. `Label::set_font(font)` заимствует ресурс, поэтому Font
должен пережить Label и все задачи рисования. Можно задать наследуемый
`StyleProperty::TextFont` через shared/local Style. Шрифта по умолчанию нет:
непустой Label без Font возвращает ошибку при рисовании, Display сохраняет запрос
перерисовки для повторной попытки.

Label копирует текст через `set_text()`, поддерживает UTF-8, Wrap/Clip, Left/Center/Right
(Auto = Left), цвет, прозрачность, неотрицательные межбуквенные/межстрочные интервалы
и padding. Геометрия задаётся явно; `text_size()` измеряет текст с padding, но не
меняет размеры. Размер шрифта — 1..4096 пикселей. Используются scalable Unicode
шрифты, face 0, grayscale A8 и кернинг; неподдержанный символ рисуется как `.notdef`.
Нет shaping/BiDi, цветных emoji, fallback, декораций, анимации, автоматических размеров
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
Это один поток и один указатель на Display; пока нет hover, клавиатуры/encoder,
focus groups, long-press, scrolling, жестов, press-lock и toggle-кнопок.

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
параллельно с SdlEventLoop. Закрытие/quit/Escape отменяют ввод и завершают poll.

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

Геометрия задаётся явно: изображение рисуется в натуральном размере по центру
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

Требуется системная **libpng >= 1.6** с simplified read API и stdio (и её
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
подкаталоге `python` сборки. Требуются CMake >= 3.18, SWIG >= 4.1 и Python 3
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
Python C API мост. Ядро и графические алгоритмы не изменены. Экспортированы
геометрия, цвета, состояния/селекторы и числовые/цветовые local styles, Font,
Label, Button, Image, DrawBuffer, PNG, Display и при включении SDL — его драйверы.
Enum представлены константами SWIG: `EventCode_Clicked`, `State_Pressed`,
`StyleProperty_BgColor` и т. п. Шрифт задаётся через `Label.set_font()`;
указательные значения стилей, shared Style и виртуальные Python-overrides пока
не экспортируются.

Владение и ограничения:

- Корень дерева принадлежит Python, native-дети — родителю C++. Обёртки детей
  и результаты обхода удерживают корень. `del child` не удаляет native-ребёнка.
  Общая политика основана на [правилах SWIG](https://www.swig.org/Doc4.1/Python.html).
- Font и PNG/DrawBuffer, назначенные Label/Image, удерживаются до уничтожения
  всего дерева, даже после замены ресурса. Display удерживает root/buffer/output,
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
  Event. Порядок, stop, изменение списка и вложенная диспетчеризация остаются
  в существующем механизме Lacon/LVGL. `send_event(code)` не принимает void* param.
- Исключение Python останавливает событие и возвращается из send_event/poll в
  Python с исходным traceback. До возврата ошибочного poll новые Python callbacks
  не вызываются. C++ исключения и GIL release не используются; весь GUI API
  выполняется на главном Python-потоке. Активный ресурс нельзя закрывать из callback.

Низкоуровневые `_lacon`, `_python_*`, `this`, `thisown`, `_tree_owner` и
`__swig_destroy__` — служебные детали; не изменяйте и не вызывайте их вручную.
Произвольное удаление native-Object вне Python-владельца не поддерживается,
соответствующего API в модуле нет. Не передавайте дерево коду C++, который может
его удалить. Инвалидирование ссылок при таком удалении требует отдельного блока.

SWIG 4.1 не разбирает `template <auto ...>`: только для парсера auto заменён на
int в Object, шаблоны исключены из привязок и не инстанцируются. C++ компилятор
читает исходный заголовок. Стандартный generated code использует throwing new:
ошибки этих аллокаций пока не переводятся в MemoryError и могут завершить процесс.
Ядро и модуль сохраняют -fno-exceptions/-fno-rtti; это ограничение прототипа.

Если CMake нашёл Python 3.11, но не Python3_INCLUDE_DIRS, установите development
пакет этой версии или явно выберите полный комплект через Python3_EXECUTABLE.
Удалять build не нужно. Запускайте модуль тем же интерпретатором, которым он
собран: расширения Python 3.6 и 3.11 несовместимы.
