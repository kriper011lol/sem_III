cmake_minimum_required(VERSION 3.16)  # Указываем минимальную версию CMake для проекта.
project(AlgBoyerMoore LANGUAGES CXX)  # Объявляем проект и используемый язык программирования.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # Создаём compile_commands.json для CMake Tools и IntelliSense.
set(CMAKE_CXX_STANDARD 17)  # Используем стандарт C++17, указанный в требованиях к проекту.
set(CMAKE_CXX_STANDARD_REQUIRED ON)  # Требуем именно выбранный стандарт C++.
set(CMAKE_CXX_EXTENSIONS OFF)  # Отключаем нестандартные расширения компилятора.
set(FLTK_USE_STATIC_LIBS ON)  # Предпочитаем статическую FLTK, чтобы EXE не требовал DLL FLTK.
set(FLTK_SKIP_FORMS TRUE)  # Не используем старые формы, загрузчики изображений и OpenGL.
set(FLTK_SKIP_IMAGES TRUE)
set(FLTK_SKIP_OPENGL TRUE)
set(FLTK_SKIP_FLUID TRUE)  # Окна создаются в коде, файлов конструктора нет.
find_package(FLTK REQUIRED)  # Находим FLTK, необходимую для графического интерфейса.
if(MINGW)  # Проверяем сборку MinGW, для которой доступна статическая библиотека FLTK.
  get_filename_component(FLTK_PREFIX "${FLTK_INCLUDE_DIR}" DIRECTORY)  # Получаем корневую папку установленной FLTK.
  set(FLTK_STATIC_LIBRARY "${FLTK_PREFIX}/lib/libfltk.a")  # Формируем путь к статической библиотеке FLTK.
  if(EXISTS "${FLTK_STATIC_LIBRARY}")  # Проверяем, что статическая FLTK действительно установлена.
    set(FLTK_LIBRARIES "${FLTK_STATIC_LIBRARY};comctl32;comdlg32;gdi32;ole32;shell32;ws2_32;uuid")  # Подключаем FLTK и системные библиотеки Windows.
    set(ALGBM_STATIC_FLTK ON)  # Запоминаем, что EXE не потребует DLL FLTK.
  endif()  # Оставляем найденную динамическую FLTK, если статическая версия отсутствует.
endif()  # Завершаем выбор статической FLTK для MinGW.
add_library(AlgBoyerMooreCore STATIC BoyerMoore.cpp)  # Собираем независимое от FLTK ядро алгоритмов.
target_include_directories(AlgBoyerMooreCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")  # Даём приложению заголовок алгоритма.
add_executable(AlgBoyerMoore WIN32 main.cpp MainWindow.cpp)  # В Windows открываем графическое окно без консоли.
target_include_directories(AlgBoyerMoore PRIVATE ${FLTK_INCLUDE_DIR})  # Добавляем каталоги заголовков FLTK.
target_link_libraries(AlgBoyerMoore PRIVATE AlgBoyerMooreCore ${FLTK_LIBRARIES})  # Подключаем ядро поиска и библиотеки FLTK к приложению.
if(MSVC)  # Проверяем использование компилятора Microsoft Visual C++.
  target_compile_options(AlgBoyerMoore PRIVATE /utf-8)  # Указываем MSVC читать исходники как UTF-8.
  target_compile_options(AlgBoyerMooreCore PRIVATE /utf-8)  # В ядре тоже есть русские строки.
endif()  # Завершаем настройку параметров MSVC.
if(MINGW)  # Проверяем, что приложение собирается компилятором MinGW.
  target_link_options(AlgBoyerMoore PRIVATE -static -static-libgcc -static-libstdc++)  # Встраиваем FLTK и рантаймы MinGW в EXE.
endif()  # Завершаем настройку статической линковки рантаймов MinGW.

# Читаем встроенные словари из исходной папки проекта.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/resources/ru_words.txt" "${CMAKE_SOURCE_DIR}/resources/en_words.txt")  # При изменении словарей CMake повторно создаёт встроенный заголовок.
file(READ "${CMAKE_SOURCE_DIR}/resources/ru_words.txt" RUSSIAN_WORDS)  # Загружаем русские слова для генератора.
file(READ "${CMAKE_SOURCE_DIR}/resources/en_words.txt" ENGLISH_WORDS)  # Загружаем английские слова для генератора.

# Создаём папку, куда будет записан автоматически сформированный заголовок.
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/generated")  # Подготавливаем каталог generated в папке сборки.

# Формируем C++-заголовок со словарями, чтобы exe не зависел от отдельных txt-файлов.
file(WRITE "${CMAKE_BINARY_DIR}/generated/DictionaryData.h"  # Начинаем генерацию заголовка со встроенными словарями.
"#ifndef ALGBYERMOORE_DICTIONARYDATA_H\n#define ALGBYERMOORE_DICTIONARYDATA_H\n"  # Используем обычную защиту заголовка без pragma once.
"namespace DictionaryData {\n"  # Создаём пространство имён для словарных данных.
"static constexpr char russian[] = R\"RUSSIANWORDS(${RUSSIAN_WORDS})RUSSIANWORDS\";\n"  # Встраиваем русский словарь как строку, совместимую с C++17.
"static constexpr char english[] = R\"ENGLISHWORDS(${ENGLISH_WORDS})ENGLISHWORDS\";\n"  # Встраиваем английский словарь как строку, совместимую с C++17.
"}\n"  # Закрываем пространство имён в создаваемом заголовке.
"#endif // ALGBYERMOORE_DICTIONARYDATA_H\n")  # Закрываем защиту от повторного включения.

# Добавляем каталог с созданным заголовком в поиск include-файлов компилятором.
target_include_directories(AlgBoyerMoore PRIVATE "${CMAKE_BINARY_DIR}/generated")  # Позволяем MainWindow.cpp подключить DictionaryData.h.

# Создаём папку с EXE и DLL, которую можно скопировать на другой компьютер Windows.
set(DIST_DIR "${CMAKE_SOURCE_DIR}/dist")

# Определяем каталог MinGW, где находятся DLL текущего компилятора и FLTK.
get_filename_component(MINGW_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)

# Добавляем DLL только для систем, где статическая FLTK недоступна.
set(WINDOWS_RUNTIME_DLLS)
if(MINGW AND NOT ALGBM_STATIC_FLTK)  # DLL MinGW не подходят сборкам MSVC.
  list(APPEND WINDOWS_RUNTIME_DLLS "${MINGW_BIN_DIR}/libfltk-1.4.dll" "${MINGW_BIN_DIR}/libgcc_s_seh-1.dll" "${MINGW_BIN_DIR}/libstdc++-6.dll")
endif()

# После Release-сборки копируем EXE и README в отдельную папку dist.
if(WIN32)
  add_custom_command(TARGET AlgBoyerMoore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:AlgBoyerMoore>" "${DIST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/README.txt" "${DIST_DIR}"
    COMMENT "Создание Windows-дистрибутива в папке dist")
  foreach(RUNTIME_DLL IN LISTS WINDOWS_RUNTIME_DLLS)
    add_custom_command(TARGET AlgBoyerMoore POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different "${RUNTIME_DLL}" "${DIST_DIR}")
  endforeach()
endif()

# Позволяем создать ZIP-архив готового дистрибутива командой cpack -G ZIP.
set(CPACK_PACKAGE_NAME "AlgBoyerMoore")
set(CPACK_PACKAGE_VERSION "1.0.0")
set(CPACK_GENERATOR "ZIP")
install(TARGETS AlgBoyerMoore RUNTIME DESTINATION ".")
install(FILES "${CMAKE_SOURCE_DIR}/README.txt" DESTINATION ".")
if(WIN32 AND WINDOWS_RUNTIME_DLLS)
  install(FILES ${WINDOWS_RUNTIME_DLLS} DESTINATION ".")
endif()
include(CPack)
