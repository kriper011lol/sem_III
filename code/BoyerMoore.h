#ifndef BOYERMOORE_H
#define BOYERMOORE_H

#include <cstddef>  // Подключаем размерный тип std::size_t для счетчика сравнений.
#include <string>   // Подключаем строки C++, чтобы хранить символы и причины сдвигов.
#include <vector>   // Храним символы строк и шаги поиска.

/* Описывает одно сравнение или служебное событие поиска.
   Эти данные нужны таблице шагов и графической визуализации. */
struct SearchStep {
    int alignment = 0;     // Хранит позицию начала образца в тексте.
    int patternIndex = -1; // Хранит индекс сравниваемого символа образца.
    int textIndex = -1;    // Хранит индекс сравниваемого символа текста.
    bool matched = false;  // Показывает совпадение символов.
    int shift = 0;         // Хранит сдвиг образца после шага.
    std::string reason;    // Хранит причину выбранного сдвига.
};

/* Храним результат поиска Бойера-Мура и данные для показа шагов. */
struct SearchResult {
    int position = -1;  // Индекс первого совпадения. Значение −1 означает, что образец не найден.
    std::vector<SearchStep> steps;   // Хранит шаги для таблицы и графики.
    std::size_t comparisons = 0;     // Хранит число сравнений символов.
    std::vector<std::string> textChars, patternChars;  // График и таблица используют те же символы, что и поиск.
};

/* Выполняет поиск подстроки по правилам плохого символа и хорошего суффикса.
   Класс также строит данные каждого шага для графики и таблицы программы. */
class BoyerMoore {
public:
    /* Выполняет поиск Бойера-Мура. */
    SearchResult search(const std::string& text, const std::string& pattern) const;
    /* Делит UTF-8 строку на целые символы. */
    static std::vector<std::string> splitUtf8(const std::string& value);

private:
    /* Строит таблицу правила хорошего суффикса. */
    static std::vector<int> buildGoodSuffix(const std::vector<std::string>& pattern);
};

#endif // BOYERMOORE_H
