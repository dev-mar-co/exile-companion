# Exile Companion

Consulta de preços para Path of Exile 2, em C++20 e Qt 6.

*This product isn't affiliated with or endorsed by Grinding Gear Games in any way.*

## Compilação

Requisitos: compilador C++20, CMake 3.25+, Ninja e Qt 6.8+.

### Fedora 44

Atualize antes de instalar: os pacotes `-devel` exigem a mesma versão do Qt que o Plasma usa.

```bash
sudo dnf upgrade --refresh
sudo dnf install gcc-c++ cmake ninja-build qt6-qtbase-devel qt6-qtdeclarative-devel qt6-qtsvg-devel \
  qt6-qttools-devel libxcb-devel xcb-util-keysyms-devel libxkbcommon-devel
# Testes do overlay e sanitizers
sudo dnf install xorg-x11-server-Xvfb openbox xdotool libasan libubsan
```

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
./build/debug/bin/exile-companion
```

Presets: `debug`, `release` e `asan`.

Para ver como um item é interpretado, sem abrir a interface:

```bash
./build/debug/bin/ec-cli --query tests/fixtures/items/rare-ring.txt   # a busca, sem enviar
./build/debug/bin/ec-cli --search Standard tests/fixtures/items/rare-ring.txt   # busca de verdade, usa a cota do seu IP
./build/debug/bin/ec-cli tests/fixtures/items/rare-ring.txt   # ou: wl-paste | ec-cli -
```

#### Sem instalar nada no sistema

```bash
podman build -t exile-companion-dev packaging/fedora
podman run --rm --security-opt label=disable -v "$PWD":/src -w /src exile-companion-dev \
  bash -c "cmake --preset debug && cmake --build --preset debug"
```

O binário resultante usa o Qt do container (6.11.3). Para executá-lo no sistema, tenha a mesma versão ou mais nova.

#### Wayland

No Wayland, o aplicativo roda por XWayland, como o jogo. Ele faz isso sozinho; `QT_QPA_PLATFORM` tem precedência, se definida.

### Windows e macOS

**Não compilado nem testado.** O CMake não depende do Fedora, mas o overlay ainda não tem backend nesses sistemas: a
janela principal informa que ele não funciona. Será preciso Qt 6.8+ e MSVC 2022 ou Xcode 15.

## Componentes de terceiros

- Dados de itens e modificadores do [Exiled Exchange 2](https://github.com/Kvan7/Exiled-Exchange-2), licença MIT
  (`data/NOTICE`).
- Fonte [Inter](https://github.com/rsms/inter), licença OFL 1.1 (`resources/fonts/Inter-LICENSE.txt`).
- Qt 6, usado sob LGPLv3 por ligação dinâmica.
