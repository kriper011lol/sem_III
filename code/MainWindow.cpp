#include "MainWindow.h"                // Подключаем объявление главного окна и пользовательских виджетов.
#include "DictionaryData.h"             // Подключаем встроенные русские и английские словари генератора.

#include <FL/fl_draw.H>                 // Подключаем рисование текста, линий и прямоугольников на графике.
#include <FL/Fl_Native_File_Chooser.H>  // Подключаем системное окно выбора TXT-файла.
#include <FL/fl_ask.H>                  // Подключаем окно fl_alert для сообщений об ошибках.
#include <FL/fl_utf8.h>                 // Считаем символы UTF-8 средствами FLTK.
#include <FL/Fl.H>                      // Подключаем таймеры, диспетчер событий и состояние клавиш FLTK.
#include <algorithm>                    // Выбираем размеры элементов и считаем сдвиги.
#include <chrono>                       // Подключаем текущее время для начального значения генератора.
#include <random>                       // Подключаем генератор случайных чисел и распределение индексов слов.
#include <sstream>                      // Подключаем строковые потоки для справки, статистики и словарей.
#include <fstream>                      // Подключаем чтение содержимого TXT-файла.
#include <iterator>                     // Получаем число готовых примеров через std::size.
#include <exception>                    // Подключаем стандартные исключения, возникающие при обработке данных.
#include <new>                          // Подключаем исключение нехватки памяти std::bad_alloc.
#include <filesystem>                   // Открываем путь UTF-8 через файловую систему C++17.
#include "Quiz.h"                       // Подключаем вопросы и окно проверки знаний.
#include <FL/Fl_Menu_Button.H>          // Выбираем пример из выпадающего меню.

/* Для каждого пункта задаем только входные данные и пояснение.
   Позицию и шаги вычисляет обычный поиск. */
struct SearchExample
{
    const char* name;
    const char* text;
    const char* pattern;
    const char* explanation;
};

static constexpr SearchExample examples[] = {
    {"Нет вхождения", "ромашка", "мак", "Ни в одной позиции все буквы образца не совпадают."},
    {"Весь текст", "строка", "строка", "Есть только одно выравнивание. Все буквы совпадают справа налево."},
    {"Образец длиннее текста", "дом", "домик", "Образец не помещается в тексте. Сравнения не нужны."},
    {"Пустой текст", "", "кот", "В пустом тексте нет позиции для непустого образца."},
    {"Пустая подстрока", "кот", "", "Пустой образец программа отклоняет без сравнений."},
    {"Оба поля пусты", "", "", "Нет ни текста, ни образца. Поиск завершается без сравнений."},
    {"Образец из одного символа", "школа", "о", "В каждой проверенной позиции сравниваем всего одну букву."},
    {"Текст из одного символа", "я", "я", "Проверяем единственную букву. Она совпадает с образцом на позиции 0."},
    {"Несколько вхождений", "лес и лес", "лес", "Слово встречается дважды. Поиск останавливается на первом вхождении."},
    {"Перекрывающиеся вхождения", "бананас", "ана", "Вхождения на позициях 1 и 3 делят букву «а». Находим только первое."},
    {"Повторяющиеся символы", "бааааа", "ааа", "Справа совпадают две буквы «а». После сдвига на один совпадут все три."},
    {"В начале текста", "снег идет", "снег", "Начальная позиция равна нулю. Сдвиг не нужен."},
    {"В конце текста", "идет снег", "снег", "Последнее допустимое выравнивание тоже проверяется."},
    // Эти примеры показывают точное сравнение символов без изменения регистра и пунктуации.
    {"Различие регистра", "мир", "Мир", "Конец «ир» совпадает, но строчная «м» отличается от заглавной «М»."},
    {"Кириллица и латиница", "кот cat", "т c", "Русская «т» и латинская «c» разделены пробелом. Начало на позиции 2."},
    {"Пробелы и пунктуация", "Да, да!", ", да!", "Запятая, пробел и восклицательный знак входят в образец. Начало на позиции 2."}
};

MainWindow* MainWindow::activeWindow_ = nullptr;  // Указатель на окно, для которого активны глобальные горячие клавиши.

// Сохраняем прежний диспетчер событий, чтобы вернуть его при закрытии окна.
Fl_Event_Dispatch MainWindow::previousEventDispatch_ = nullptr;  // До создания окна FLTK использует свой стандартный диспетчер.

/* Проверяет, что байты файла образуют корректную строку UTF-8. */
static bool isValidUtf8(const std::string& value)
{
    // Проходим по строке, начиная с первого байта очередного символа.
    for (std::size_t position = 0; position < value.size();)
    {

        const unsigned char first = static_cast<unsigned char>(value[position]);  // Получаем беззнаковое значение первого байта UTF-8 символа.

        // Обычный ASCII символ занимает один байт.
        if (first < 0x80)
        {
            ++position;
            continue;
        }

        std::size_t length = 0;  // Определяем длину многобайтового символа и допустимые границы второго байта.
        unsigned char minimumSecond = 0x80;
        unsigned char maximumSecond = 0xBF;
        if (first >= 0xC2 && first <= 0xDF) length = 2;
        else if (first == 0xE0) { length = 3; minimumSecond = 0xA0; }
        else if (first >= 0xE1 && first <= 0xEC) length = 3;
        else if (first == 0xED) { length = 3; maximumSecond = 0x9F; }
        else if (first >= 0xEE && first <= 0xEF) length = 3;
        else if (first == 0xF0) { length = 4; minimumSecond = 0x90; }
        else if (first >= 0xF1 && first <= 0xF3) length = 4;
        else if (first == 0xF4) { length = 4; maximumSecond = 0x8F; }
        else return false;

        if (position + length > value.size()) return false;  // Отклоняем обрезанный символ в конце файла.

        const unsigned char second = static_cast<unsigned char>(value[position + 1]);  // Проверяем второй байт с учетом запрета лишних и недопустимых кодов.
        if (second < minimumSecond || second > maximumSecond) return false;

        // Проверяем остальные байты продолжения.
        for (std::size_t offset = 2; offset < length; ++offset)
        {

            const unsigned char next = static_cast<unsigned char>(value[position + offset]);  // Каждый байт продолжения должен находиться в диапазоне 80-BF.
            if (next < 0x80 || next > 0xBF) return false;
        }

        position += length;  // Переходим к следующему целому символу.
    }

    return true;  // Все символы успешно прошли проверку кодировки.
}

/* Переводим Windows-1251 в UTF-8 через коды символов Unicode.
   ASCII-байты сохраняем, а русские буквы и знаки берем из таблицы CP1251. */
static bool decodeWindows1251(const std::string& bytes, std::string& result)
{
    // Таблица для байтов 0x80–0xBF. Ноль обозначает неопределенный байт 0x98.
    static constexpr unsigned codes[] = {
        0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021,
        0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
        0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0,      0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
        0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7,
        0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
        0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7,
        0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457
    };

    result.clear();
    for (unsigned char byte : bytes)
    {
        if (byte < 0x80)
        {
            result.push_back(static_cast<char>(byte));  // ASCII уже совпадает с UTF-8.
            continue;
        }

        const unsigned code = byte >= 0xC0 ? 0x0410 + byte - 0xC0 : codes[byte - 0x80];  // Буквы А-я идут подряд.
        if (code == 0) return false;  // Неопределенный байт означает ошибку кодировки.

        char symbol[4];  // Буфер для одного символа UTF-8.
        const int length = fl_utf8encode(code, symbol);  // FLTK записывает байты Unicode-символа.
        result.append(symbol, length);  // Добавляем символ в итоговую строку.
    }
    return true;
}

/* Открывает файл по UTF-8 пути и читает байты без влияния системной кодировки. */
static bool readFileBytes(const char* filename, std::string& content, std::string& error)
{
    std::ifstream file(std::filesystem::u8path(filename), std::ios::binary | std::ios::ate);  // Поток сам закроет файл при любом выходе.
    if (!file)
    {
        error = "Не удалось открыть выбранный файл. Проверьте путь и права доступа.";
        return false;
    }

    const std::streamoff size = file.tellg();  // Проверяем размер до выделения памяти.
    if (size < 0 || !file.seekg(0))
    {
        error = "Не удалось определить размер выбранного файла.";
        return false;
    }
    if (size > 5 * 1024 * 1024)
    {
        error = "Файл слишком большой. Можно загрузить TXT-файл размером до 5 МБ.";
        return false;
    }

    content.resize(static_cast<std::size_t>(size));
    if (size && !file.read(content.data(), size))
    {
        error = "Не удалось полностью прочитать выбранный файл.";
        return false;
    }
    return true;
}

/* Заменяет все варианты переноса строк одним пробелом, не склеивая слова. */
static std::string normalizeLineBreaks(const std::string& value)
{
    std::string result;  // Собираем строку для поля «Текст».
    bool afterLineBreak = false;  // Запоминаем, что между символами был один или несколько переносов.
    for (std::size_t i = 0; i < value.size(); ++i)
    {
        const char current = value[i];
        if (current == '\r' || current == '\n')
        {
            afterLineBreak = true;  // Группа CRLF, LF или CR позже даст не более одного пробела.
            if (current == '\r' && i + 1 < value.size() && value[i + 1] == '\n') ++i;  // Считаем CRLF одним переносом.
            continue;
        }
        if (afterLineBreak && !result.empty() && result.back() != ' ' && current != ' ' && current != '\t') result.push_back(' ');  // Не склеиваем последнее и первое слова строк.
        afterLineBreak = false;
        result.push_back(current);  // Сохраняем обычный символ и пунктуацию без изменений.
    }
    return result;
}

/* Оставляем слова длиной от двух до тридцати букв выбранного языка. */
static bool isWordForLanguage(const std::string& word, bool russian)
{
    if (!russian)
    {
        return word.size() >= 2 && word.size() <= 30 &&
               word.find_first_not_of("abcdefghijklmnopqrstuvwxyz") == std::string::npos;
    }

    if (!isValidUtf8(word)) return false;  // Поврежденные строки словаря пропускаем.
    const auto letters = BoyerMoore::splitUtf8(word);  // Русские буквы считаем по символам, а не по байтам.
    if (letters.size() < 2 || letters.size() > 30) return false;

    // В UTF-8 русские буквы от А до я идут подряд, а е и е стоят отдельно.
    for (const auto& letter : letters)
    {
        if (letter == "е" || letter == "е") continue;
        if (letter < "А" || letter > "я") return false;
    }
    return true;
}

/* Загружает словарь выбранного языка из ресурсов, включенных в проект. */
static std::vector<std::string> loadDictionary(bool russian)
{

    std::istringstream dictionaryFile(russian ? DictionaryData::russian : DictionaryData::english);  // Создаем поток из словаря, встроенного в скомпилированную программу.

    std::vector<std::string> words;  // Создаем контейнер слов.

    std::string word;  // Считываем словарь построчно.
    while (std::getline(dictionaryFile, word))
    {

        if (!word.empty() && word.back() == '\r') word.pop_back();  // Убираем возврат каретки из Windows-строки.

        if (words.empty() && word.compare(0, 3, "\xEF\xBB\xBF") == 0)
            word.erase(0, 3);  // Убираем BOM из начала словаря, если он есть.

        if (isWordForLanguage(word, russian)) words.push_back(word);  // Добавляем только слова выбранного языка.
    }

    return words;  // Возвращаем готовый словарь.
}

/* Создает область, в которой отображается текст и перемещение образца. */
SearchCanvas::SearchCanvas(int x, int y, int w, int h, const SearchResult& result)
    : Fl_Widget(x, y, w, h), result_(result)
{

    box(FL_DOWN_BOX);  // Рисуем рамку вокруг области визуализации.
}

/* Обновляет данные графики после изменения шага поиска. */
void SearchCanvas::setCurrentStep(int stepIndex)
{
    stepIndex_ = stepIndex;  // Запоминаем выбранный шаг.

    redraw();  // Просим FLTK перерисовать графику.
}

/* Рисует текст, образец, сравниваемые символы и фактический сдвиг. */
void SearchCanvas::draw()
{

    fl_push_clip(x(), y(), w(), h());  // Ограничиваем рисование границами виджета.

    fl_color(FL_WHITE);  // Очищаем область белым фоном.
    fl_rectf(x(), y(), w(), h());

    const auto& textChars = result_.textChars;  // Используем готовые символы последнего поиска.
    const auto& patternChars = result_.patternChars;

    const int availableWidth = std::max(1, w() - 32);  // Рассчитываем размер ячейки под доступную ширину.
    const int totalTextChars = std::max(1, static_cast<int>(textChars.size()));
    const int cellWidth = std::max(16, std::min(38, availableWidth / totalTextChars));

    const int fontSize = std::max(10, std::min(16, cellWidth - 4));  // Масштабируем шрифт вместе с размером ячейки, но не делаем его слишком мелким.
    fl_font(FL_HELVETICA, fontSize);

    const int left = x() + 14;  // Устанавливаем координаты строк текста и образца.
    const int textY = y() + 46;  // Оставляем место под подпись над первой строкой.
    const int patternY = y() + 100;  // Образец не перекрывает подпись и пояснение внизу.

    int alignment = 0;  /* Получаем сведения о текущем шаге.
    По умолчанию рисуем образец от начала текста, если шаг еще не выбран. */

    int activeTextIndex = -1;  // Эти индексы остаются -1, пока не появится конкретная сравниваемая пара символов.
    int activePatternIndex = -1;

    int shift = 0;  // Сдвиг и причина нужны только для шага, на котором алгоритм меняет выравнивание.
    bool isMismatch = false;
    bool isFound = false;
    const char* reason = "";  // Читаем пояснение прямо из текущего шага.
    bool notFound = false;

    // Проверяем, что индекс шага находится в допустимых пределах.
    if (stepIndex_ >= 0 && stepIndex_ < static_cast<int>(result_.steps.size()))
    {

        const SearchStep& step = result_.steps[stepIndex_];  // Берем текущий шаг алгоритма.

        alignment = step.alignment;  // Выравнивание образца относительно текста.

        activeTextIndex = step.textIndex;  // Индексы сравниваемых символов.
        activePatternIndex = step.patternIndex;

        isMismatch = step.patternIndex >= 0 && !step.matched;  // Служебные строки не считаем ошибками.
        shift = step.shift;

        reason = step.reason.c_str();
        notFound = step.patternIndex == -2;  // Служебная строка завершает поиск без совпадения.
        // Перед сообщением об отсутствии вхождения записан последний сдвиг с индексами несовпадения.
        if (notFound && stepIndex_ > 0)
        {
            const auto& lastShift = result_.steps[stepIndex_ - 1];
            activeTextIndex = lastShift.textIndex;
            activePatternIndex = lastShift.patternIndex;
            isMismatch = true;  // Оставляем красную подсветку последнего сравнения.
        }

        isFound = step.patternIndex == -1 && step.matched;  // Подсветка не зависит от текста пояснения.

        // На отдельном шаге сдвига перемещаем образец ровно на рассчитанное число символов.
        // Индекс несовпавшего символа текста сохраняем, чтобы показать причину сдвига.
        if (!isFound && step.shift > 0 && step.patternIndex >= 0)
        {
            alignment += step.shift;
            activePatternIndex = -1;
        }
    }

    fl_color(FL_BLACK);  // Подписываем строки графики.
    fl_draw("Текст", x() + 12, y() + 22);
    fl_draw("Найти", x() + 12, y() + 73);

    // Определяем количество символов, которое помещается в область.
    const int visibleCells = std::max(0, std::min(
        static_cast<int>(textChars.size()),
        (w() - 28) / cellWidth));

    const int maxStart = std::max(0, static_cast<int>(textChars.size()) - visibleCells);  /* При длинном тексте прокручиваем фрагмент к текущему выравниванию образца.
    Это позволяет видеть сравниваемые символы, не уменьшая шрифт до нечитаемого. */
    const int focus = activePatternIndex >= 0 ? activeTextIndex : alignment;  // В длинном образце показываем именно сравниваемую пару.
    const int startIndex = std::clamp(focus - visibleCells / 3, 0, maxStart);

    // Отрисовываем ячейки текста.
    for (int i = 0; i < visibleCells; ++i)
    {

        const int absoluteIndex = startIndex + i;  // Переводим индекс ячейки из видимого фрагмента в индекс исходного текста.

        const bool alreadyFound = isFound && absoluteIndex >= alignment &&
            absoluteIndex < alignment + static_cast<int>(patternChars.size());  // Совпадение одно, поэтому обходить историю не нужно.

        Fl_Color background = alreadyFound ? fl_rgb_color(190, 240, 190) : FL_WHITE;  /* Выбираем цвет фона: найденное совпадение, активное сравнение или обычный фон.
        Сначала оставляем зеленым символ, входящий в уже найденное вхождение. */

        if (absoluteIndex == activeTextIndex && isMismatch) background = fl_rgb_color(255, 190, 190);  // Несовпавший символ выделяем красным, чтобы показать место остановки сравнения.

        else if (absoluteIndex == activeTextIndex && activePatternIndex >= 0) background = fl_rgb_color(210, 230, 255);  // Совпавший сравниваемый символ выделяем голубым, если несовпадения не было.

        const int cellX = left + i * cellWidth;  // Рисуем фон и рамку ячейки.
        fl_color(background);
        fl_rectf(cellX, textY - 22, cellWidth, 30);
        fl_color(FL_GRAY);
        fl_rect(cellX, textY - 22, cellWidth, 30);

        fl_color(FL_BLACK);  // Выравниваем символ по центру ячейки.
        int textWidth = 0;
        int textHeight = 0;
        fl_measure(textChars[absoluteIndex].c_str(), textWidth, textHeight);
        fl_draw(textChars[absoluteIndex].c_str(), cellX + (cellWidth - textWidth) / 2, textY - 3);
    }

    // Отрисовываем образец на текущем выравнивании.
    const int first = std::max(0, startIndex - alignment);
    const int end = std::min(static_cast<int>(patternChars.size()), startIndex + visibleCells - alignment);
    for (int i = first; i < end; ++i)  // Обрабатываем только видимую часть образца.
    {

        const int textIndex = alignment + i;  // Рассчитываем индекс ячейки текста, на которой находится символ образца.

        const int visibleIndex = textIndex - startIndex;  // Переводим индекс исходного текста в индекс видимого фрагмента.

        Fl_Color background = FL_WHITE;  // По умолчанию образец имеет белый фон.

        if (isFound) background = fl_rgb_color(190, 240, 190);  // Найденное вхождение выделяем зеленым.

        // Текущий сравниваемый символ выделяем отдельно.
        if (textIndex == activeTextIndex && i == activePatternIndex)
        {
            // Выбираем красный цвет для ошибки или голубой для успешно сравниваемой пары.
            background = isMismatch ? fl_rgb_color(255, 190, 190)
                                    : fl_rgb_color(210, 230, 255);
        }

        const int cellX = left + visibleIndex * cellWidth;  // Рисуем ячейку образца.
        fl_color(background);
        fl_rectf(cellX, patternY - 22, cellWidth, 30);
        fl_color(FL_GRAY);
        fl_rect(cellX, patternY - 22, cellWidth, 30);

        fl_color(FL_BLACK);  // Центрируем символ образца в ячейке.
        int charWidth = 0;
        int charHeight = 0;
        fl_measure(patternChars[i].c_str(), charWidth, charHeight);
        fl_draw(patternChars[i].c_str(), cellX + (cellWidth - charWidth) / 2, patternY - 3);
    }

    // Показываем величину сдвига и причину, чтобы переход был понятен.
    if (shift > 0 && !isFound)
    {

        std::string shiftLabel = "Сдвиг: +" + std::to_string(shift);  // Число позиций, на которое сместился образец.

        fl_color(FL_BLUE);  // Показываем величину сдвига под образцом.
        fl_draw(shiftLabel.c_str(), x() + 12, y() + h() - 28);
    }

    // Для завершенного поиска без совпадений выводим понятный итог.
    if (notFound)
    {
        fl_color(FL_RED);
        fl_font(FL_HELVETICA_BOLD, 15);
        fl_draw(reason, x() + 12, y() + h() - 10);  // При пустом образце показываем причину завершения.
    }
    else if (*reason)
    {
        fl_color(FL_BLACK);
        fl_draw(reason, x() + 12, y() + h() - 10);
    }

    fl_pop_clip();  // Возвращаем исходную область рисования.
}

/* Настраивает таблицу шагов алгоритма. */
StepsTable::StepsTable(int x, int y, int w, int h, const SearchResult& result)
    : Fl_Table_Row(x, y, w, h), result_(result)
{
    // Шрифт таблицы задается через fl_font() при отрисовке каждой ячейки.

    rows(0);  // Устанавливаем начальное количество строк и четыре столбца.
    cols(4);

    row_header(0);  // Отключаем заголовок строк и включаем заголовки столбцов.
    col_header(1);
    col_header_height(26);

    row_resize(0);
    col_resize(1);

    end();  // Завершаем группу таблицы, чтобы следующие виджеты не попали внутрь нее.
}

/* Загружает шаги и возвращает таблицу к началу списка. */
void StepsTable::setSteps()
{
    fl_font(FL_HELVETICA, 14);
    reasonWidth_ = 300;  // Оставляем место под оба правила сдвига.
    // Длину строк достаточно измерить один раз при загрузке новой истории.
    for (const auto& step : result_.steps)
    {
        if (step.reason.empty()) continue;
        const std::string reason = std::to_string(step.shift) + "  " + step.reason;
        reasonWidth_ = std::max(reasonWidth_, static_cast<int>(fl_width(reason.c_str())) + 14);
    }
    rows(static_cast<int>(result_.steps.size()));
    row_height_all(25);  // Задаем высоту после создания строк.
    col_position(0);

    resize(x(), y(), w(), h());  // Пересчитываем ширину причин для новой истории.

    currentStep_ = -1;  // Сбрасываем выделение текущего шага.

    row_position(0);  // При новом поиске прокручиваем таблицу к началу, а не к произвольному индексу.

    redraw();  // Перерисовываем таблицу.
}

void StepsTable::enableSummary()
{
    summaryMode_ = true;  // Используем тот же виджет как самостоятельную таблицу итогов.
    cols(2);  // Для итога нужны только показатель и его значение.
    summary_.clear();  // Убираем прежние результаты при сбросе поиска.
    summary_.push_back({"Статус", "Ожидание поиска"});  // До поиска показываем нейтральное состояние.
    rows(1);
    row_position(0);
    col_position(0);
    resize(x(), y(), w(), h());  // Сбрасываем прокрутку вместе с прежними значениями.
    redraw();
}

/* Показываем результат поиска, число сравнений, сдвигов и шагов Бойера-Мура. */
void StepsTable::setSummary(const std::string& pattern)
{
    const auto& result = result_;
    const bool found = result.position >= 0;  // Позиция 0 тоже означает совпадение.
    const bool emptyInput = result.textChars.empty() || pattern.empty();
    const auto shifts = std::count_if(result.steps.begin(), result.steps.end(),
        [](const SearchStep& step) { return step.shift > 0; });  // Один сдвиг может пропустить несколько позиций.

    summary_.clear();
    summary_.push_back({"Статус", emptyInput ? "Пустые данные" : found ? "Совпадение найдено" : "Совпадение не найдено"});
    summary_.push_back({"Первая позиция", found ? std::to_string(result.position) : "Не найдено"});
    summary_.push_back({"Сравнений символов", std::to_string(result.comparisons)});  // Число проверенных пар символов образца и текста.
    summary_.push_back({"Искомый образец", pattern});
    summary_.push_back({"Найденный фрагмент", found ? pattern : "Не найдено"});  // При точном совпадении фрагмент равен образцу.
    summary_.push_back({"Длина образца", std::to_string(result.patternChars.size())});
    summary_.push_back({"Выполнено сдвигов", std::to_string(shifts)});
    summary_.push_back({"Шагов визуализации", std::to_string(result.steps.size())});
    const char* reason = found ? "Первое совпадение" : "Позиции исчерпаны";  // Краткий итог помещается в столбец.
    if (result.textChars.empty()) reason = pattern.empty() ? "Оба поля пусты" : "Пустой текст";  // Различаем два случая пустого текста.
    else if (result.comparisons == 0) reason = result.steps.back().reason.c_str();  // Показываем причину пропуска сравнений.
    summary_.push_back({"Завершение", reason});
    rows(static_cast<int>(summary_.size()));
    row_height_all(22);  // Сохраняем компактную высоту строк итогов.
    row_position(0);  // При новом поиске показываем статус и первые показатели.
    col_position(0);  // Возвращаем прокрутку к названиям показателей.
    resize(x(), y(), w(), h());  // Пересчитываем ширину значений для горизонтальной прокрутки.
    redraw();  // Показываем обновленный итог.
}

/* Устанавливает номер шага, который должен быть визуально выделен. */
void StepsTable::setCurrentStep(int step)
{

    currentStep_ = step;  // Запоминаем текущий шаг для подсветки строки.

    const int firstVisibleRow = row_position();  // Определяем первую видимую строку и количество строк в области просмотра.
    const int visibleRows = std::max(1, (h() - col_header_height() - Fl::scrollbar_size() - 4) / 25);  // Учитываем полосу прокрутки.

    // Прокручиваем таблицу только тогда, когда текущий шаг вышел за видимую область.
    // Благодаря этому таблица не скачет при каждом сравнении.
    if (currentStep_ >= 0 &&
        (currentStep_ < firstVisibleRow || currentStep_ >= firstVisibleRow + visibleRows))
    {
        row_position(currentStep_);
    }

    redraw();  // Обновляем отображение выделенной строки.
}

/* Подстраивает столбцы под ширину окна. */
void StepsTable::resize(int x, int y, int w, int h)
{

    Fl_Table_Row::resize(x, y, w, h);  // Выполняем стандартное изменение размеров таблицы.

    if (summaryMode_)
    {
        fl_font(FL_HELVETICA, 14);
        int labelWidth = 135;  // Выделяем под названия столько места, сколько им нужно.
        for (const auto& item : summary_)
            labelWidth = std::max(labelWidth, static_cast<int>(fl_width(item.first.c_str())) + 16);
        int valueWidth = std::max(185, w - labelWidth - 25);  // Остальную ширину отдаем результатам.
        // Для длинных значений разрешаем горизонтальную прокрутку.
        for (const auto& item : summary_)
            valueWidth = std::max(valueWidth, static_cast<int>(fl_width(item.second.c_str())) + 16);
        col_width(0, labelWidth);
        col_width(1, valueWidth);
        return;
    }

    col_width(0, 55);  // Оставляем первые столбцы фиксированной ширины.
    col_width(1, 90);  // Оставляем место под позицию образца.
    fl_font(FL_HELVETICA, 14);  // Измеряем значения тем же шрифтом, что используется при рисовании.
    const int availableWidth = std::max(0, w - 55 - 90 - 24);  // Оставляем место под первые столбцы и полосу прокрутки.
    const int comparisonWidth = std::max(250, availableWidth * 44 / 100);  // Выделяем сравнению умеренную долю свободной ширины.
    col_width(2, comparisonWidth);

    col_width(3, std::max(reasonWidth_, availableWidth - comparisonWidth));  // Оставшееся место отдаем причинам сдвига.

    redraw();  // Перерисовываем таблицу после изменения размеров.
}

/* Рисует заголовки и ячейки таблицы. */
void StepsTable::draw_cell(TableContext context, int row, int col,
                            int X, int Y, int W, int H)
{

    fl_font(FL_HELVETICA, 14);  // Каждый раз задаем одинаковый шрифт, чтобы выделение строки не меняло оформление.

    // Рисуем заголовок столбца.
    if (context == CONTEXT_COL_HEADER)
    {

        const char* names[] = {"№", "Позиция", "Сравнение", "Сдвиг / причина"};  // Названия столбцов таблицы.
        const char* summaryNames[] = {"Показатель", "Результат"};  // Подписываем столбцы отдельной таблицы итогов.

        fl_push_clip(X, Y, W, H);  // Ограничиваем отрисовку областью заголовка.

        fl_color(fl_rgb_color(225, 230, 238));  // Задаем фон заголовка.
        fl_rectf(X, Y, W, H);

        fl_color(FL_BLACK);  // Выводим название столбца.
        fl_draw(summaryMode_ ? summaryNames[col] : names[col], X + 5, Y + H - 8);

        fl_color(FL_GRAY);  // Рисуем границу заголовка.
        fl_rect(X, Y, W, H);

        fl_pop_clip();  // Завершаем отрисовку заголовка.
        return;
    }

    // Рисуем итог отдельно от шагов и не выделяем его как текущую операцию.
    if (context == CONTEXT_CELL && summaryMode_ && row >= 0 && row < static_cast<int>(summary_.size()))
    {
        const auto index = static_cast<std::size_t>(row);  // Итоги находятся в отдельной таблице.
        const auto& item = summary_[index];
        fl_push_clip(X, Y, W, H);  // Не выводим текст за границы текущей ячейки.
        fl_color(index == 0 ? fl_rgb_color(205, 220, 240) : fl_rgb_color(239, 245, 251));
        fl_rectf(X, Y, W, H);  // Выделяем итоговый блок отдельным фоном.
        fl_color(FL_GRAY);
        fl_rect(X, Y, W, H);
        fl_color(FL_BLACK);
        if (index == 0) fl_font(FL_HELVETICA_BOLD, 14);  // Заголовок итога делаем заметнее остальных строк.
        if (col == 0) fl_draw(item.first.c_str(), X + 5, Y + H - 8);  // В одной колонке показываем название показателя.
        if (col == 1) fl_draw(item.second.c_str(), X + 5, Y + H - 8);  // Рядом показываем фактическое значение.
        fl_pop_clip();
        return;
    }

    // Рисуем содержимое обычной ячейки.
    if (context == CONTEXT_CELL && !summaryMode_ && row >= 0 && row < static_cast<int>(result_.steps.size()))
    {

        fl_push_clip(X, Y, W, H);  // Ограничиваем рисование областью ячейки.

        if (row == currentStep_) fl_color(fl_rgb_color(205, 225, 255));  // Выделяем текущий шаг голубым, остальные строки чередуем по фону.
        else fl_color(row % 2 ? fl_rgb_color(248, 249, 251) : FL_WHITE);

        fl_rectf(X, Y, W, H);  // Рисуем фон и границу ячейки.
        fl_color(FL_GRAY);
        fl_rect(X, Y, W, H);

        const SearchStep& step = result_.steps[row];  // Формируем текст для текущего столбца.
        std::string cellText;

        if (col == 0) cellText = std::to_string(row + 1);  // Номер шага.

        else if (col == 1) cellText = std::to_string(step.alignment);  // Позиция выравнивания образца.
        // Сравниваемые символы или найденное вхождение.
        else if (col == 2)
        {
            if (step.shift > 0) cellText = "Сдвиг образца";  // Не показываем предыдущее сравнение как повторную проверку.
            else if (step.patternIndex >= 0)
            {
                cellText = "найти[" + std::to_string(step.patternIndex) + 
                "] / текст[" + std::to_string(step.textIndex) + "]";
                if (step.patternIndex < static_cast<int>(result_.patternChars.size()) && step.textIndex >= 0 && step.textIndex < static_cast<int>(result_.textChars.size()))
                {
                    cellText += "  " + result_.patternChars[step.patternIndex] + (step.matched ? " = " : " ≠ ") + result_.textChars[step.textIndex];  // Показываем символы и результат их сравнения.
                }
            }
            else if (step.patternIndex == -2)
            {

                cellText = "Вхождение не найдено";  // Отдельный итоговый шаг сообщает, что совпадений нет.
            }
            else
            {

                cellText = "Найдено вхождение";  // Шаг с найденным совпадением.
            }
        }
        // Величина сдвига и его причина.
        else
        {
            cellText = std::to_string(step.shift) + "  " + step.reason;
        }

        fl_color(FL_BLACK);  // Отображаем текст ячейки.
        fl_draw(cellText.c_str(), X + 6, Y + H - 8);

        fl_pop_clip();  // Завершаем рисование ячейки.
    }
}

/* Подбираем высоту справки и теории по ширине поля.
   FLTK сама учитывает шрифт и переносы слов. */
static void fitText(Fl_Multiline_Output* field, Fl_Scroll* scroll)
{
    fl_font(field->textfont(), field->textsize());
    const int width = std::max(1, scroll->w() - 24);  // Оставляем место для полосы прокрутки.
    int available = std::max(1, width - 16);
    int height = 0;
    fl_measure(field->value(), available, height, 0);
    field->resize(scroll->x() + 8, scroll->y() + 8, width, height + 2 * fl_height());  // Не обрезаем последнюю строку.
}

/* Создает окно, элементы управления, графику, таблицу и справку. */
MainWindow::MainWindow()
    : Fl_Window(1100, 760, "Алгоритм Бойера-Мура")
{

    begin();  // Создаем постоянную верхнюю область, которая видна на обеих вкладках.
    projectTitle_ = new Fl_Box(8, 6, 1084, 20, "Курсовой проект по дисциплине Алгоритмы и структуры данных. Тема: Поиск подстроки в строке: алгоритм Бойера-Мура");
    studentInfo_ = new Fl_Box(8, 27, 1084, 18, "Нгуен Чонг Хай Хоанг, группа ДИНРб-21/2");

    projectTitle_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);  // Выравниваем обе надписи по левому краю окна.
    studentInfo_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);

    projectTitle_->labelsize(15);  // Делаем строку с темой немного заметнее строки с данными автора.
    studentInfo_->labelsize(13);

    tabs_ = new Fl_Tabs(8, 50, 1084, 702);  // Создаем вкладки ниже информации о курсовом проекте.

    // Создаем вкладку поиска.
    demo_ = new Fl_Group(8, 74, 1084, 674, "Поиск");  // Вкладка начинается под новой верхней областью.

    textInput_ = new Fl_Input(100, 94, 960, 30, "Текст:");  // Поле исходного текста занимает отдельную полную строку.

    patternInput_ = new Fl_Input(100, 134, 960, 30, "Найти:");  // Поле образца также находится на отдельной строке.

    languageLabel_ = new Fl_Box(256, 204, 112, 16, "Язык генерации");  // Подпись языка вынесена ниже текстовых полей.
    languageLabel_->labelsize(12);
    languageLabel_->align(FL_ALIGN_CENTER | FL_ALIGN_INSIDE);

    languageChoice_ = new Fl_Choice(256, 174, 112, 30, nullptr);  // Создаем список выбора языка генерации в строке действий.

    languageChoice_->add("Русский");  // Добавляем русский язык.

    languageChoice_->add("English");  // Добавляем английский язык.

    languageChoice_->value(0);  // По умолчанию выбираем русский язык.

    runButton_ = new Fl_Button(20, 174, 85, 30, "Найти");  // Создаем кнопку поиска.

    randomButton_ = new Fl_Button(113, 174, 135, 30, "Генерация");  // Создаем кнопку генерации текста перед выбором языка.

    languageChoice_->tooltip("Язык текста, который будет создан кнопкой «Генерация»");  // Подсказка объясняет назначение выбора языка.

    loadButton_ = new Fl_Button(376, 174, 125, 30, "Открыть .txt");  // Создаем кнопку открытия текстового файла.
    theoryButton_ = new Fl_Button(599, 174, 82, 30, "Теория");  // Отдельная кнопка открывает независимое окно теории.
    testsButton_ = new Fl_Button(699, 174, 78, 30, "Тесты");  // Визуально отделяем запуск тестов от управления шагами.
    examplesMenu_ = new Fl_Menu_Button(695, 174, 145, 30, "Особые случаи");
    for (const auto& example : examples) examplesMenu_->add(example.name);  // Порядок меню совпадает с порядком примеров.
    examplesMenu_->when(FL_WHEN_RELEASE_ALWAYS);  // Разрешаем повторно выбрать тот же случай.
    examplesMenu_->callback([](Fl_Widget*, void* data) {
        auto* window = static_cast<MainWindow*>(data);
        const int index = window->examplesMenu_->value();
        if (index < 0 || index >= static_cast<int>(std::size(examples))) return;  // Меню закрыли без выбора.
        const auto& example = examples[index];
        window->textInput_->value(example.text);
        window->patternInput_->value(example.pattern);
        window->runSearch(true);  // Показываем результат примера без предупреждений о вводе.
        window->exampleHint_->label(example.explanation);
    }, this);

    firstButton_ = new Fl_Button(20, 234, 100, 30, "|< Начало");  // Кнопки пошагового управления.
    previousButton_ = new Fl_Button(128, 234, 100, 30, "< Назад");
    nextButton_ = new Fl_Button(236, 234, 100, 30, "Вперед >");
    playButton_ = new Fl_Button(344, 234, 90, 30, "Авто");  // Кнопка меняет название на «Стоп» во время воспроизведения.

    speedSlider_ = new Fl_Slider(442, 234, 280, 24, nullptr);  // Ползунок скорости автоматического воспроизведения.
    speedLabel_ = new Fl_Box(442, 258, 280, 16, "Интервал");
    speedLabel_->align(FL_ALIGN_CENTER | FL_ALIGN_INSIDE);
    speedSlider_->type(FL_HORIZONTAL);
    speedSlider_->bounds(0.03, 1.0);
    speedSlider_->value(0.25);

    canvas_ = new SearchCanvas(20, 278, 1045, 140, result_);  // Создаем область графической визуализации.

    tableTitle_ = new Fl_Box(20, 428, 1045, 22, "История выполнения алгоритма");  // Отдельный заголовок отделяет таблицу от графики.
    tableTitle_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    tableTitle_->labelsize(15);
    tableHint_ = new Fl_Box(20, 450, 600, 28);
    tableHint_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
    tableHint_->labelsize(12);
    tableHint_->label("Строка показывает позицию образца, сравниваемые символы и причину сдвига. Индексы начинаются с нуля. Сдвиг 0 означает, что образец пока не перемещается.");
    tableHint_->tooltip("найти[1] - символ образца с индексом 1; текст[3] - символ текста с индексом 3. После несовпадения два правила помогают безопасно пропустить лишние позиции.");  // Расшифровываем индексы и выбор сдвига.
    // Отделяем итог от истории шагов.
    stepsTable_ = new StepsTable(20, 454, 1045, 180, result_);  // Таблица находится ниже заголовка и графической области.
    summaryTitle_ = new Fl_Box(700, 428, 300, 22, "Итоги поиска");  // Отдельно подписываем таблицу результатов.
    summaryTitle_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
    exampleHint_ = new Fl_Box(700, 450, 300, 54);
    exampleHint_->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_WRAP);  // Переносим пояснение по ширине итогов.
    exampleHint_->labelsize(13);
    summaryTable_ = new StepsTable(700, 454, 300, 180, result_);  // Создаем второй независимый табличный элемент.
    summaryTable_->enableSummary();

    statusBox_ = new Fl_Box(20, 718, 1045, 25, "");
    statusBox_->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);

    runButton_->callback(runCallback, this);  // Подключаем обработчики кнопок.
    randomButton_->callback(randomCallback, this);
    loadButton_->callback(loadCallback, this);
    theoryButton_->callback(theoryCallback, this);
    testsButton_->callback(testsCallback, this);
    firstButton_->callback(firstCallback, this);
    previousButton_->callback(previousCallback, this);
    nextButton_->callback(nextCallback, this);
    playButton_->callback(playCallback, this);

    textInput_->when(FL_WHEN_CHANGED);  // Сообщаем окну о каждом изменении текста или искомой подстроки.
    patternInput_->when(FL_WHEN_CHANGED);
    textInput_->callback(inputChangedCallback, this);
    patternInput_->callback(inputChangedCallback, this);

    // Горячие клавиши обрабатываются глобальным обработчиком окна.
    // Это позволяет перехватывать команды даже при фокусе в поле ввода.

    demo_->end();  // Завершаем группу вкладки поиска.

    // Создаем вкладку справки.
    help_ = new Fl_Group(8, 74, 1084, 674, "Справка");  // Вкладка справки использует ту же новую высоту.

    // Добавляем прокручиваемую область, чтобы весь учебный материал был доступен.
    helpScroll_ = new Fl_Scroll(16, 82, 1060, 648);  // Прокрутка начинается ниже заголовков окна.

    helpScroll_->begin();  // Начинаем размещать содержимое внутри области прокрутки.

    helpText_ = new Fl_Multiline_Output(24, 52, 1028, 1);  // Создаем поле справки с начальной высотой, которая позже будет рассчитана по содержимому.

    helpText_->wrap(1);  // Включаем перенос строк, чтобы текст не уходил за правую границу.

    // Устанавливаем справку с непрерывными абзацами, чтобы перенос выполнялся по ширине окна.
    helpText_->value(R"HELP(СПРАВКА: АЛГОРИТМ Бойера-Мура
========================================

1. ГОРЯЧИЕ КЛАВИШИ
Ctrl+1 - открыть вкладку «Справка».
Ctrl+2 - предыдущий шаг.
Ctrl+3 - следующий шаг.
Ctrl+4 - перейти к началу.
Ctrl+5 - выполнить поиск.
Ctrl+6 - работает как кнопка «Авто / Стоп»: запускает или останавливает авто.
Ctrl+7 - останавливает авто, не меняя текущий шаг.
Ctrl+O - открыть TXT-файл.
Ctrl+G - сгенерировать новый текст.
Esc - останавливает авто, не меняя текущий шаг.

2. ПОРЯДОК РАБОТЫ
1) Введи текст вручную, сгенерируй его или открой TXT-файл.
2) Введи искомую подстроку в поле «Найти».
3) Нажми «Найти» или Ctrl+5.
4) Изучай сравнения и сдвиги кнопками «Назад» и «Вперед».
5) Для автоматического показа нажми «Авто» или Ctrl+6. Повторное нажатие кнопки «Стоп» или Ctrl+6 останавливает показ.
6) Измени скорость ползунком «Интервал».
7) Нажми «Стоп», Ctrl+7 или Esc для остановки без изменения текущего шага.
8) Нажми «Начало» для возврата к первому шагу.
)HELP");

    helpText_->insert_position(0);  // Ставим курсор в начало текста, чтобы справка открывалась с первого раздела.

    helpScroll_->scroll_to(0, 0);  // Возвращаем прокрутку в верхнюю левую точку.

    helpScroll_->end();  // Завершаем группу прокрутки после создания текста справки.

    help_->end();  // Завершаем вкладку справки.

    tabs_->end();  // Завершаем группы и назначаем изменяемую область окна.
    end();

    theoryWindow_ = new Fl_Window(760, 600, "Теория: алгоритм Бойера-Мура");  // Создаем независимое окно с учебным материалом.
    theoryWindow_->begin();
    theoryScroll_ = new Fl_Scroll(10, 10, 740, 580);  // Добавляем прокрутку для длинной теории.
    theoryScroll_->begin();
    theoryText_ = new Fl_Multiline_Output(18, 18, 720, 560);  // Высота текста создает прокрутку без потери структуры.
    theoryText_->wrap(1);
    theoryText_->value(R"THEORY(ТЕОРИЯ: АЛГОРИТМ БОЙЕРА-МУРА
========================================

Алгоритм Бойера-Мура ищет образец в тексте, сравнивая символы справа налево. Поэтому при несовпадении он часто может сдвинуть образец сразу на несколько позиций, а не проверять каждую позицию по очереди.

1. ПРАВИЛО ПЛОХОГО СИМВОЛА
Для буквы текста берем ее последний индекс в образце или −1, если ее нет. Вычитаем этот индекс из позиции несовпадения в образце. Если разность меньше единицы, берем единицу.

2. ПРАВИЛО ХОРОШЕГО СУФФИКСА
Если справа уже совпала часть образца, алгоритм ищет такое же вхождение этого суффикса в другой части образца или использует подходящую границу образца. Это тоже позволяет сделать безопасный большой сдвиг.

3. ВЫБОР СДВИГА
Для несовпадения программа вычисляет оба допустимых сдвига и выбирает больший. В истории выполнения видны значения правила плохого символа и хорошего суффикса, поэтому ход алгоритма можно проверить по шагам.

4. РЕЗУЛЬТАТ
Поиск останавливается сразу после первого полного совпадения. Если образец не найден, образец сдвигается до выхода за последнюю допустимую позицию, после чего программа сообщает об отсутствии вхождения.

5. СТОЛБЕЦ «СДВИГ / ПРИЧИНА»
Сдвиг - это перемещение начала образца вправо относительно текста. Алгоритм пропускает позиции, в которых совпадение невозможно. Правило плохого символа учитывает символ текста при несовпадении, а правило хорошего суффикса - уже совпавшую справа часть образца. Программа вычисляет оба допустимых сдвига и выбирает больший безопасный. Число в таблице показывает, на сколько позиций переместился образец.

Например, если правило плохого символа предлагает сдвиг 2, а хорошего суффикса - 1, алгоритм сдвигает образец на 2 позиции.

6. КАК ЧИТАТЬ ИСТОРИЮ
Позиции текста и образца отсчитываются с нуля: первый символ имеет индекс 0. Запись найти[1] обозначает второй символ образца, а текст[3] - четвертый символ текста. На шаге сравнения сдвиг равен нулю, потому что образец еще не переместился. После несовпадения в следующей строке показаны значения двух правил и выбранный сдвиг. Он может быть больше единицы: алгоритм пропускает позиции, в которых совпадение невозможно.

7. Алгоритм Бойера-Мура

Шаг 1. Разбиваем текст T и образец P на символы UTF-8. Их длины обозначим n и m. Если образец пуст или длиннее текста, записываем причину завершения без сравнений.

Шаг 2. Строим таблицу last. Идем по образцу слева направо и записываем индекс каждой буквы. При повторе заменяем старый индекс новым. Для отсутствующей буквы при поиске используем −1.

Шаг 3. Готовим массивы good и border длины m + 1. Граница строки - ее начало, которое совпадает с концом и короче самой строки. Например, у «абаб» есть граница «аб».

Идем с конца образца. В border сохраняем начала границ суффиксов. Если предыдущие буквы различаются, для еще не заполненной ячейки good записываем расстояние между началами и переходим к более короткой границе. Так находим другое место для совпавшей части с отличающейся буквой перед ней. Вторым проходом заполняем оставшиеся ячейки по границам всего образца. Так можно совместить конец совпавшей части с началом образца.

Шаг 4. Ставим образец на позицию s = 0. Сравниваем справа налево. Каждую проверку символов записываем как шаг. Если совпали все символы, сохраняем s и завершаем поиск.

Шаг 5. При несовпадении на индексе j берем большее из двух смещений. Записываем сдвиг отдельным шагом и начинаем сравнения заново. Если s > n − m, образец уже не помещается и вхождения нет.

Псевдокод
  если m = 0 или m > n: завершить без вхождения
  построить last и good для P
  s = 0
  пока s ≤ n − m:
      j = m − 1
      пока j ≥ 0 и P[j] = T[s + j]:
          j = j − 1
      если j < 0: вернуть s
      k = last для T[s + j] или −1, если буквы нет
      s = s + max(1, j − k, good[j + 1])
  вернуть «не найдено»

Пример. Ищем «abc» в «xxabc».
1. При s = 0 сравниваем P[2] = c и T[2] = a. Буквы разные.
2. Последняя a в образце имеет индекс 0. Первое правило дает 2 − 0 = 2, второе дает good[3] = 1. Сдвигаемся на 2.
3. При s = 2 сравниваем c с c, b с b, затем a с a. Все буквы совпали.
4. Ответ - позиция 2. Получилось 4 сравнения, 1 сдвиг и 1 завершающий шаг. Всего 6 шагов.

8. СЛОЖНОСТЬ АЛГОРИТМА БОЙЕРА-МУРА

Считаем только сравнения символов образца с текстом до первого вхождения или завершения поиска без совпадений. Подготовка таблиц и отрисовка в счетчик не входят.

При 1 ≤ m ≤ n образец помещается в (n − m + 1) возможных позициях. На одной позиции выполняется не более m сравнений, поэтому общая верхняя граница числа сравнений равна (n − m + 1) · m. Правила сдвига позволяют пропускать позиции. При несовпадении на первом сравниваемом символе и сдвигах на m число сравнений порядка n/m.

Разбор строк занимает O(n + m) времени и памяти. Таблицы требуют O(m) памяти и в среднем O(m) времени на подготовку при обычной работе хеш-таблицы. Для k записанных шагов дополнительно нужна память O(k).
)THEORY");
    fitText(theoryText_, theoryScroll_);  // Рассчитываем высоту после заполнения теории.
    theoryText_->insert_position(0);
    theoryScroll_->end();
    theoryWindow_->end();
    theoryWindow_->resizable(theoryScroll_);

    resizable(nullptr);  // Вкладки заполняют доступную область окна.

    size_range(820, 700);  // Не позволяем уменьшить окно до размеров, при которых элементы станут нечитаемыми.

    resize(x(), y(), w(), h());  // Сразу располагаем все элементы с учетом добавленной верхней области.

    activeWindow_ = this;  // Запоминаем окно, которому должны принадлежать горячие клавиши.

    // Сохраняем действующий диспетчер только при первой установке нашего обработчика.
    if (Fl::event_dispatch() != eventDispatch)
    {

        previousEventDispatch_ = Fl::event_dispatch();  // Запоминаем диспетчер FLTK или другого кода, чтобы не нарушить его работу.

        Fl::event_dispatch(eventDispatch);  // Перехватываем клавиатуру до полей ввода, таблицы и остальных виджетов.
    }

}

/* Возвращает прежний диспетчер событий при закрытии окна. */
MainWindow::~MainWindow()
{

    stopPlayback();  // Удаляем ожидающий таймер до уничтожения элементов окна.

    if (Fl::event_dispatch() == eventDispatch) Fl::event_dispatch(previousEventDispatch_);  // Возвращаем диспетчер, который работал до создания главного окна.

    if (activeWindow_ == this) activeWindow_ = nullptr;  // Сбрасываем активное окно, если оно совпадает с текущим.

    if (theoryWindow_)
    {
        theoryWindow_->hide();  // Скрываем независимое окно до удаления его виджетов.
        delete theoryWindow_;  // Освобождаем окно теории, которое не является дочерним окном главного окна.
        theoryWindow_ = nullptr;
    }
}

/* Получает событие FLTK до того, как его обработает виджет с фокусом. */
int MainWindow::eventDispatch(int event, Fl_Window* window)
{

    if (activeWindow_ && window == activeWindow_ && activeWindow_->handleHotkey(event)) return 1;  // Обрабатываем горячую клавишу только в главном окне программы.

    if (previousEventDispatch_) return previousEventDispatch_(event, window);  // Передаем остальные события прежнему диспетчеру, если он был установлен.

    return Fl::handle_(event, window);  // Используем стандартную обработку FLTK, когда другого диспетчера не было.
}

/* Выполняет действие горячей клавиши и не передает обработанную клавишу виджету. */
int MainWindow::handleHotkey(int event)
{
    if (event != FL_KEYDOWN || !shown()) return 0;  // Обрабатываем нажатия только в открытом окне.

    const int key = Fl::event_key();
    if (key == FL_Escape)
    {
        stopPlayback();  // Esc останавливает показ без изменения текущего шага.
        return 1;
    }

    if (!Fl::event_state(FL_CTRL)) return 0;  // Остальные команды работают с Ctrl.

    // Вызываем те же методы, что и кнопки главного окна.
    switch (key)
    {
        case '1': showHelp(); break;
        case '2': previousStep(); break;
        case '3': nextStep(); break;
        case '4': firstStep(); break;
        case '5': runSearch(); break;
        case '6': togglePlayback(); break;
        case '7': stopPlayback(); break;
        case 'g': case 'G': generateRandom(); break;
        case 'o': case 'O': loadTextFile(); break;
        default: return 0;  // Остальные сочетания передаем FLTK.
    }
    return 1;
}

/* Перестраивает расположение элементов при изменении размера окна. */
void MainWindow::resize(int x, int y, int w, int h)
{

    Fl_Window::resize(x, y, w, h);  // Изменяем размер самого окна; координаты x и y относятся к экрану.

    const int clientWidth = std::max(1, w);  // Дочерние элементы размещаем относительно клиентской области, поэтому x и y не прибавляем.
    const int clientHeight = std::max(1, h);

    projectTitle_->resize(8, 6, std::max(1, clientWidth - 16), 20);  // Оставляем сверху место для темы проекта и данных автора.
    studentInfo_->resize(8, 27, std::max(1, clientWidth - 16), 18);

    tabs_->resize(8, 50, std::max(1, clientWidth - 16), std::max(1, clientHeight - 58));  // Растягиваем вкладки в области под постоянными надписями.

    const int groupWidth = std::max(1, clientWidth - 16);  // Подгоняем содержимое вкладок под их внутреннюю область.
    const int groupHeight = std::max(1, clientHeight - 82);  // Учитываем две строки информации и заголовок вкладок.
    demo_->resize(8, 74, groupWidth, groupHeight);  // Сдвигаем вкладку поиска ниже верхних надписей.
    help_->resize(8, 74, groupWidth, groupHeight);  // Сдвигаем вкладку справки ниже верхних надписей.

    // Растягиваем область прокрутки справки вместе с вкладкой.
    helpScroll_->resize(16, 82, std::max(1, clientWidth - 32), std::max(1, clientHeight - 98));  // Оставляем видимой верхнюю область окна.

    fitText(helpText_, helpScroll_);  // При изменении ширины пересчитываем переносы справки.

    const int inputWidth = std::max(180, clientWidth - 120);  // Поля текста и образца занимают всю доступную строку до правого отступа.
    textInput_->resize(100, 94, inputWidth, 30);  // Поле «Текст» растягивается вместе с окном и не пересекается с выбором языка.
    patternInput_->resize(100, 134, inputWidth, 30);  // Поле «Найти» располагается на отдельной строке.

    runButton_->resize(20, 174, 85, 30);  // Строка действий начинается ниже обоих полей ввода.
    randomButton_->resize(113, 174, 135, 30);
    languageChoice_->resize(256, 174, 112, 30);  // Язык генерации вынесен на отдельную строку и не перекрывает текст.
    languageLabel_->resize(256, 204, 112, 16);
    loadButton_->resize(376, 174, 125, 30);
    theoryButton_->resize(509, 174, 82, 30);
    testsButton_->resize(609, 174, 78, 30);  // Оставляем небольшой промежуток перед тестами.
    const int menuWidth = std::min(145, clientWidth - 710);  // Сохраняем отступ справа в узком окне.
    examplesMenu_->resize(695, 174, menuWidth, 30);
    examplesMenu_->labelsize(menuWidth < 135 ? 11 : 14);  // Оставляем место для стрелки меню.

    firstButton_->resize(20, 234, 100, 30);  // Кнопки шагов вынесены на самостоятельную строку.
    previousButton_->resize(128, 234, 100, 30);
    nextButton_->resize(236, 234, 100, 30);
    playButton_->resize(344, 234, 90, 30);

    const int sliderX = 442;  // Ползунок начинается после кнопок управления шагами.
    const int sliderWidth = std::min(200, std::max(120, clientWidth - sliderX - 45));  // Ограничиваем длину ползунка даже в большом окне.
    speedSlider_->resize(sliderX, 234, sliderWidth, 24);
    speedLabel_->resize(sliderX, 258, sliderWidth, 16);

    const int canvasHeight = 160;  // Две строки символов и подписи помещаются без перекрытий.
    const int contentWidth = std::max(250, clientWidth - 55);
    canvas_->resize(20, 278, contentWidth, canvasHeight);  // Графика заканчивается до заголовка таблицы.

    const int tableTitleY = 278 + canvasHeight + 10;  // Отделяем таблицу от графики свободным отступом.
    const int historyWidth = contentWidth * 60 / 100;  // Истории отдаем большую часть ширины.
    tableTitle_->resize(20, tableTitleY, historyWidth, 22);
    summaryTitle_->resize(30 + historyWidth, tableTitleY, contentWidth - historyWidth - 10, 22);  // Заголовки находятся на одном уровне.
    exampleHint_->resize(summaryTitle_->x(), tableTitleY + 22, summaryTitle_->w(), 54);  // Занимаем свободное место над таблицей.
    tableHint_->resize(20, tableTitleY + 22, historyWidth, 54);  // Оставляем место для пояснения с переносами.
    const int tableY = tableTitleY + 78;  // Таблица располагается строго под своим заголовком.

    const int statusHeight = 22;
    const int bottomMargin = 24;  // Оставляем место до нижней рамки вкладки.

    const int tableHeight = std::max(80, clientHeight - tableY - statusHeight - bottomMargin);  // Рассчитываем высоту таблицы по оставшемуся свободному пространству.
    stepsTable_->resize(20, tableY, historyWidth, tableHeight);
    summaryTable_->resize(30 + historyWidth, tableY, contentWidth - historyWidth - 10, tableHeight);  // Таблицы растягиваются вместе с окном.

    statusBox_->resize(20, tableY + tableHeight + 2, contentWidth, statusHeight);  // Строка состояния находится под статистикой.
}

/* Проверяет ввод, выполняет поиск Бойера-Мура и обновляет итоги. */
void MainWindow::runSearch(bool example)
{

    stopPlayback();  // Останавливаем воспроизведение предыдущего поиска.

    try
    {
        const std::string text = textInput_->value();
        const std::string pattern = patternInput_->value();  // Сохраняем образец для текущего поиска.
        // При обычном поиске проверяем оба поля до запуска алгоритма.
        if (!example)
        {
            if (text.empty())
            {
                fl_alert("Введите текст в поле Текст.");
                return;
            }
            if (pattern.empty())
            {
                fl_alert("Введите подстроку в поле Найти.");
                return;
            }

            // Русская буква занимает несколько байтов, но считается одним символом.
            if (fl_utf_nb_char((const unsigned char*)pattern.data(), patternInput_->size()) >
                fl_utf_nb_char((const unsigned char*)text.data(), textInput_->size()))
            {
                fl_alert("Искомая подстрока длиннее текста.");
                return;
            }
        }

        result_ = algorithm_.search(text, pattern);

        stepIndex_ = 0;
        exampleHint_->label("");  // При ручном поиске убираем пояснение предыдущего примера.
        stepsTable_->setSteps();
        summaryTable_->setSummary(pattern);  // Итоги не меняются при просмотре шагов.
        updateView();
    }
    catch (const std::bad_alloc&)
    {

        fl_alert("Недостаточно памяти для выполнения поиска.");  // Сообщаем, что для построения шагов не хватило памяти.
        return;
    }
    catch (const std::exception& error)
    {

        fl_alert("Не удалось выполнить поиск: %s", error.what());  // Показываем текст стандартной ошибки, не оставляя интерфейс в неопределенном состоянии.
        return;
    }
}

/* Обновляет графику, выделение шага и статистику поиска. */
void MainWindow::updateView()
{

    canvas_->setCurrentStep(stepIndex_);  // Меняем только выбранный шаг.

    stepsTable_->setCurrentStep(stepIndex_);  // Выделяем текущую строку таблицы, не перемещая ее произвольно.

    std::ostringstream status;  // Формируем информацию о текущем шаге.
    status << "Шаг " << (result_.steps.empty() ? 0 : stepIndex_ + 1)
            << " из " << result_.steps.size()
            << " | ";
    if (result_.steps.empty()) status << "ожидание поиска";
    else if (result_.textChars.empty() && result_.patternChars.empty()) status << "введите текст и образец";
    else if (result_.textChars.empty()) status << "введите текст";
    else if (result_.patternChars.empty()) status << "введите образец";
    else status << (result_.position == -1 ? "совпадение не найдено" : "найдено первое совпадение");

    statusBox_->copy_label(status.str().c_str());  // Обновляем строку состояния.
}

/* Переходит к следующему шагу алгоритма. */
void MainWindow::nextStep(bool fromPlayback)
{

    if (!fromPlayback) stopPlayback();  // Ручной переход отменяет авто, чтобы таймер не изменил шаг одновременно с пользователем.

    // Если есть следующий шаг, выбираем его.
    if (stepIndex_ + 1 < static_cast<int>(result_.steps.size()))
    {
        ++stepIndex_;
        updateView();

        if (fromPlayback && stepIndex_ + 1 >= static_cast<int>(result_.steps.size())) stopPlayback();  // После показа последнего шага больше не оставляем запущенный таймер.
    }
    // В конце списка останавливаем автоматическое воспроизведение.
    else
    {
        stopPlayback();

        statusBox_->label("Достигнут последний шаг алгоритма.");  // Показываем причину, по которой переход дальше невозможен.
    }
}

/* Останавливает воспроизведение и возвращается на предыдущий шаг. */
void MainWindow::previousStep()
{

    stopPlayback();  // Останавливаем таймер, чтобы ручное управление не конфликтовало с авто.

    // Уменьшаем индекс, если мы не в начале.
    if (stepIndex_ > 0)
    {
        --stepIndex_;
        updateView();
    }
    else
    {

        statusBox_->label("Вы уже на первом шаге алгоритма.");  // Сообщаем, что первый шаг уже выбран.
    }
}

/* Возвращается к первому шагу алгоритма. */
void MainWindow::firstStep()
{

    stopPlayback();  // Останавливаем автоматический режим.

    stepIndex_ = 0;  // Устанавливаем первый шаг и сбрасываем таблицу к началу.
    stepsTable_->row_position(0);

    updateView();  // Обновляем графику и подсветку.
}

/* Запускает автоматическое воспроизведение шагов. */
void MainWindow::startPlayback()
{

    if (playing_) return;  // Не создаем второй таймер, если автоматическое воспроизведение уже идет.

    // Не запускаем авто, пока пользователь не выполнил успешный поиск.
    if (result_.steps.empty())
    {

        fl_alert("Сначала выполните поиск, чтобы появились шаги алгоритма.");  // Объясняем, почему воспроизведение не началось.
        return;
    }

    playing_ = true;  // Устанавливаем состояние воспроизведения.

    playButton_->label("Стоп");  // Показываем, что повторное нажатие этой же кнопки остановит авто.

    Fl::add_timeout(speedSlider_->value(), timerCallback, this);  // Запускаем таймер с текущим интервалом.
}

/* Останавливает автоматическое воспроизведение. */
void MainWindow::stopPlayback()
{

    playing_ = false;  // Сбрасываем флаг воспроизведения.

    Fl::remove_timeout(timerCallback, this);  // Удаляем ожидающий таймер.

    if (playButton_) playButton_->label("Авто");  // Возвращаем подпись, которая предлагает запустить автоматическое воспроизведение.
}

/* Переключает автоматическое воспроизведение тем же способом для кнопки и Ctrl+6. */
void MainWindow::togglePlayback()
{
    // Останавливаем работающий таймер, сохраняя показанный шаг.
    if (playing_)
    {

        stopPlayback();  // Метод остановки также возвращает кнопке подпись «Авто».
    }
    else
    {

        startPlayback();  // При выключенном авто запускаем существующий механизм таймера.
    }
}

/* Генерирует текст на выбранном языке из словаря, включенного в проект. */
void MainWindow::generateRandom()
{
    /* Защищаем генерацию от ошибок памяти и данных словаря,
       потому что текст создается из набора случайно выбранных слов. */
    try
    {

        const bool russian = languageChoice_->value() == 0;  // Определяем выбранный язык.

        static std::vector<std::string> russianWords;
        static std::vector<std::string> englishWords;
        auto& words = russian ? russianWords : englishWords;  // Кэшируем словарь каждого языка отдельно.
        if (words.empty()) words = loadDictionary(russian);

        if (words.empty())
        {
            fl_alert("Во встроенном словаре нет подходящих слов. Проверьте словарь при сборке.");
            return;
        }

        // Инициализируем генератор случайных чисел один раз.
        static std::mt19937 generator(static_cast<unsigned>(
            std::chrono::steady_clock::now().time_since_epoch().count()));

        std::uniform_int_distribution<std::size_t> distribution(0, words.size() - 1);  // Выбираем равномерное распределение индексов словаря.

        // Создаем текст из десяти случайных слов выбранного языка.
        std::string text;  // Храним сформированную строку.
        for (int i = 0; i < 10; ++i)
        {
            if (i > 0) text += ' ';  // Перед каждым словом, кроме первого, добавляем пробел.
            text += words[distribution(generator)];  // Получаем слово по случайному индексу.
        }

        stopPlayback();  // Таймер старой истории не должен менять новый текст.
        textInput_->value(text.c_str());  // Показываем новый текст, по которому пользователь будет выполнять следующий поиск.

        patternInput_->value("");  // Очищаем прежнюю подстроку при каждой генерации текста.

        // Сохраняем новый текст и сбрасываем образец, чтобы графика не показывала старый поиск.
        result_ = SearchResult{};  // Сбрасываем шаги и позиции основного алгоритма.
        result_.textChars = BoyerMoore::splitUtf8(text);  // Показываем символы нового текста до поиска.
        stepIndex_ = 0;  // Возвращаем индекс к начальному состоянию.

        stepsTable_->setSteps();  // Убираем старые строки таблицы, относящиеся к предыдущему тексту.
        summaryTable_->enableSummary();  // После генерации снова показываем ожидание поиска.
        exampleHint_->label("");  // Сгенерированный текст уже не относится к примеру.

        canvas_->setCurrentStep(-1);  // Для нового текста еще нет шага поиска.
        statusBox_->label("Текст сгенерирован. Введите подстроку в поле «Найти».");
    }
    catch (const std::bad_alloc&)
    {

        fl_alert("Недостаточно памяти для генерации текста.");  // Сообщаем о нехватке памяти во время формирования строки.
    }
    catch (const std::exception& error)
    {

        fl_alert("Не удалось сгенерировать текст: %s", error.what());  // Показываем причину стандартной ошибки генерации.
    }
}

/* Проверяем кодировку до передачи строки в FLTK.
   Возвращаем сообщение об ошибке, не меняя текст в поле ввода. */
static std::string decodeText(const std::string& content, std::string& oneLine)
{
    if (content.empty()) return "Выбранный файл пустой.";

    const char* encodingError = "Неподдерживаемая или поврежденная кодировка файла. Поддерживаются ASCII, UTF-8 и Windows-1251.";

    // Отклоняем сигнатуры неподдерживаемых форматов до попытки чтения CP1251.
    if (content.compare(0, 2, "\xFF\xFE") == 0 || content.compare(0, 2, "\xFE\xFF") == 0)
        return encodingError;

    // Нулевые байты и управляющие символы, кроме переносов и табуляции, недопустимы в обычном TXT.
    for (unsigned char byte : content)
        if ((byte < 0x20 && byte != '\t' && byte != '\r' && byte != '\n') || byte == 0x7F)
            return encodingError;

    std::string decoded;
    if (content.compare(0, 3, "\xEF\xBB\xBF") == 0)
    {
        decoded = content.substr(3);  // Убираем служебные байты, которые не должны попадать в текст.
        if (!isValidUtf8(decoded)) return "Не удалось прочитать UTF-8 файл: повреждена кодировка.";
    }
    else if (isValidUtf8(content)) decoded = content;  // ASCII и UTF-8 без BOM уже готовы для отображения.
    else if (!decodeWindows1251(content, decoded)) return encodingError;  // Пробуем единственную поддерживаемую однобайтовую кодировку.
    oneLine = normalizeLineBreaks(decoded);  // Заменяем CRLF, LF и CR одним пробелом перед показом текста.
    if (oneLine.empty()) return "Выбранный файл не содержит текста.";
    return {};
}

/* Открывает TXT-файл и загружает его содержимое в поле текста. */
void MainWindow::loadTextFile()
{

    Fl_Native_File_Chooser chooser;  // Создаем стандартный системный диалог Windows для выбора файла.

    chooser.title("Открыть текстовый файл");  // Устанавливаем заголовок и фильтр текстовых файлов.
    chooser.type(Fl_Native_File_Chooser::BROWSE_FILE);
    chooser.filter("Текстовые файлы (*.txt)\t*.txt\nВсе файлы (*.*)\t*.*");  // Первый фильтр выбран по умолчанию, второй оставляет доступ к другим файлам.
    chooser.filter_value(0);

    const int chooserResult = chooser.show();  // Показываем системное окно выбора файла и сохраняем код его завершения.

    // Отмена выбора не является ошибкой и не должна менять текущий текст.
    if (chooserResult == 1)
    {

        return;  // Выходим без сообщений, потому что пользователь отменил действие сам.
    }

    // Сообщаем об ошибке самого системного диалога выбора файла.
    if (chooserResult != 0)
    {

        fl_alert("Не удалось открыть окно выбора файла: %s", chooser.errmsg() ? chooser.errmsg() : "неизвестная ошибка");  // Берем подробный текст у FLTK, если он доступен.
        return;
    }

    const char* filename = chooser.filename();  // Получаем полный путь к выбранному файлу.

    // Не пытаемся открыть пустой путь, если диалог не вернул имя файла.
    if (!filename || !*filename)
    {

        fl_alert("Не удалось получить имя выбранного файла.");  // Сообщаем, что имя выбранного файла отсутствует.
        return;
    }

    /* Читаем файл во временную строку, чтобы при ошибке
       не заменить текст пользователя частично прочитанными данными. */
    try
    {
        std::string content;  // Сначала сохраняем необработанные байты выбранного файла.
        std::string readError;
        if (!readFileBytes(filename, content, readError))
        {
            fl_alert("%s", readError.c_str());  // Даем понятную причину и оставляем возможность выбрать файл еще раз.
            return;
        }

        std::string oneLine;
        const auto error = decodeText(content, oneLine);
        if (!error.empty())
        {
            fl_alert("%s", error.c_str());  // При ошибке оставляем предыдущий текст и его историю.
            return;
        }

        textInput_->value(oneLine.c_str());  // Передаем полностью проверенное содержимое в поле исходного текста.

        runSearch();  // Запускаем поиск по загруженному тексту с прежней подстрокой.
    }
    catch (const std::bad_alloc&)
    {

        fl_alert("Недостаточно памяти для загрузки файла.");  // Не меняем поле, если памяти для чтения файла не хватило.
    }
    catch (const std::exception& error)
    {

        fl_alert("Не удалось загрузить файл: %s", error.what());  // Сообщаем о стандартной ошибке чтения файла.
    }
}

/* Переключает интерфейс на вкладку справки. */
void MainWindow::showHelp()
{

    if (tabs_ && help_) tabs_->value(help_);  // Выбираем вторую вкладку, содержащую справку.

    if (helpText_) helpText_->insert_position(0);  // Ставим курсор в начало, чтобы справка открывалась с первого раздела.

    if (helpScroll_) helpScroll_->scroll_to(0, 0);  // Возвращаем прокрутку к верхнему краю страницы справки.
}

/* Открывает отдельное окно с теорией и возвращает текст к началу. */
void MainWindow::showTheory()
{
    if (!theoryWindow_) return;  // Защищаемся от вызова во время уничтожения главного окна.

    if (theoryText_) theoryText_->insert_position(0);  // Теория всегда открывается с заголовка.
    if (theoryScroll_) theoryScroll_->scroll_to(0, 0);  // Возвращаем вертикальную прокрутку наверх.
    theoryWindow_->show();  // Окно можно закрыть независимо, не завершая основную программу.
    theoryWindow_->take_focus();
}

/* На время проверки знаний останавливаем показ шагов.
   При закрытии теста возвращаемся к тому же месту поиска. */
void MainWindow::runTests()
{
    stopPlayback();
    Quiz::Window quiz;
    quiz.show();
    while (quiz.shown()) Fl::wait();  // Обрабатываем события до закрытия окна теста.
}

/* Обработчик кнопки поиска вызывает основной метод поиска. */
void MainWindow::runCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->runSearch();  // Выполняем поиск.
}

/* Обработчик кнопки генерации текста. */
void MainWindow::randomCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->generateRandom();  // Генерируем текст и сбрасываем старую историю.
}

/* Обработчик кнопки открытия текстового файла. */
void MainWindow::loadCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->loadTextFile();  // Открываем диалог выбора TXT-файла.
}

/* Обработчик отдельной кнопки теории. */
void MainWindow::theoryCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->showTheory();  // Теория открывается в отдельном окне.
}

/* Открываем вопросы по алгоритму. */
void MainWindow::testsCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->runTests();  // Не смешиваем запуск тестов с обычным поиском.
}

/* Останавливает авто, если пользователь начал менять текст или подстроку. */
void MainWindow::inputChangedCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->stopPlayback();  // Убираем таймер, чтобы он не показывал шаги для уже измененных данных.
}

/* Обработчик кнопки перехода к началу. */
void MainWindow::firstCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->firstStep();  // Возвращаемся к первому шагу.
}

/* Обработчик кнопки предыдущего шага. */
void MainWindow::previousCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->previousStep();  // Переходим на предыдущий шаг.
}

/* Обработчик кнопки следующего шага. */
void MainWindow::nextCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->nextStep();  // Переходим на следующий шаг.
}

/* Обработчик кнопки автоматического воспроизведения. */
void MainWindow::playCallback(Fl_Widget*, void* data)
{
    static_cast<MainWindow*>(data)->togglePlayback();  // Переключаем авто тем же методом, который вызывается по Ctrl+6.
}

/* Таймер выполняет следующий шаг и продолжает воспроизведение. */
void MainWindow::timerCallback(void* data)
{

    MainWindow* window = static_cast<MainWindow*>(data);  // Получаем указатель на главное окно.

    if (!window->playing_) return;  // Если воспроизведение остановлено, ничего не делаем.

    window->nextStep(true);  // Выполняем следующий шаг, не останавливая воспроизведение как при ручном переходе.

    // Если режим авто еще активен, назначаем следующий вызов таймера.
    if (window->playing_)
    {
        Fl::repeat_timeout(window->speedSlider_->value(), timerCallback, window);
    }
}
