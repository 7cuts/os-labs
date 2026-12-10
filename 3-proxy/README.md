
# Сборка (Linux)

Зависимости для сборки:

1. meson
2. компилятор C23 (gcc, clang)

```sh
cd src/

# сделать единожды
meson setup builddir

# чтобы установить уровень логирования, можно передать в meson setup
# флаг -Dc_args='-DLOG_LEVEL=LEVEL_DEBUG' (и другие уровни INFO WARN ERROR)

meson compile -C builddir

```

## Debug сборка

```sh
# единожды
meson setup build-debug --buildtype=debug

meson compile -C build-debug
```

# Запуск

Предполагается, что вы собирали по гайду выше
```sh
# at src/
./buiddir/proxy
```
