# QuestInterpreter

QuestInterpreter — консольный интерпретатор DSL для описания квестов в компьютерных играх на C11. Программа разбирает файлы сценариев, проверяет их структуру и выполняет команды. Также предусмотрен игровой режим с управлением квестами, прогрессом персонажа, наградами и сохранениями.

## Требования

- ОС: Linux
- Компилятор: GCC с поддержкой C11
- Инструменты: GNU Make

## Сборка

```shell
make
```

После сборки появится исполняемый файл `compile_quest`.

Для запуска тестов:

```shell
make test
```

Для отладочной сборки с AddressSanitizer и UndefinedBehaviorSanitizer:

```shell
make debug
```

Исходный код находится в каталоге `src/`.

## Запуск

Запуск интерпретатора:

```shell
./compile_quest tests/vm/first.quest
```

Просмотр токенов:

```shell
./compile_quest --scan tests/vm/first.quest
```

Запуск игрового режима:

```shell
./compile_quest --game tests/game/loader.quest
```

Запуск игры со встроенными начальными квестами:

```shell
./compile_quest --game
```

## Структура проекта

```text
src/
├── app/       точка входа
├── engine/    Scanner, Parser, AST, Script и VM
├── game/      игровая логика и система квестов
├── io/        работа с файлами
├── session/   управление игровой сессией
└── ui/        консольные меню и ввод
```

## Документы

- `docs/documentation.md` — цель, результат, архитектура и ограничения проекта.
- `VIDEO.md` — видеодемонстрация проекта.