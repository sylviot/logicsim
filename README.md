# LogicSim

**Simulador interativo de circuitos lógicos digitais** escrito em C99 com SDL2.
Projete circuitos visualmente, crie componentes reutilizáveis e acompanhe a
simulação em tempo real.

**Interactive digital logic circuit simulator** written in C99 with SDL2.
Design circuits visually, create reusable custom components, and watch the
simulation run in real time.

![LogicSim screenshot placeholder](assets/logicsim.png)

---

## Funcionalidades / Features

- **Portas lógicas nativas / Built-in gates** — AND, NOT, CLOCK
- **Componentes customizados / Custom components** — componha qualquer porta ou
  subcircuito e salve como componente reutilizável / compose any gate or
  sub-circuit and save it as a reusable component
- **Design hierárquico / Hierarchical design** — componentes podem conter outros
  componentes em qualquer profundidade / components can nest other components to
  arbitrary depth (NAND → OR → NOR → SR-LATCH → D-LATCH)
- **Simulação em tempo real / Real-time simulation** — roda em thread separada
  com velocidade configurável / runs on a separate thread at a configurable
  speed (0 – 1000 Hz)
- **Canvas interativo / Interactive canvas** — arraste nós, desenhe fios,
  mova a câmera, alterne valores de entrada com um clique / drag nodes, draw
  wires, pan the view, toggle input values with a click
- **Salvar / Carregar fluxos — Save / Load flows** — designs completos são
  armazenados como JSON na pasta `flows/` / complete circuit designs are stored
  as JSON in the `flows/` directory
- **Criador de componentes / Component creator** — diálogo embutido com
  mini-canvas ao vivo salva na pasta `components/` / built-in dialog with a live
  mini-canvas that saves to the `components/` directory
- **Testes unitários / Unit tests** — suite de testes sem interface gráfica para
  o motor de simulação / headless test suite for the simulation engine

### Componentes incluídos / Components included

| Componente / Component | Descrição / Description |
|------------------------|-------------------------|
| NAND | AND + NOT |
| OR | De Morgan: NAND(NOT A, NOT B) |
| NOR | OR + NOT |
| XOR | OR + NAND + AND |
| SR-LATCH | Latch Set/Reset com NOR cruzados / Cross-coupled NOR gates |
| D-LATCH | Latch transparente D / Transparent D latch |
| CLOCK2 | Gerador de clock / Clock generator |
| R-EDGE | Detector de borda de subida / Rising-edge detector |
| 1b REGISTER | Registrador de 1 bit / 1-bit register |

---

## Requisitos / Requirements

| Dependência / Dependency | Versão / Version |
|--------------------------|------------------|
| GCC (MinGW-w64) | ≥ 12 |
| SDL2 | ≥ 2.0 |
| MSYS2 | qualquer recente / any recent |

> O projeto atualmente tem como alvo **Windows** via
> [MSYS2](https://www.msys2.org/) / MinGW-w64. Para portar para Linux ou macOS
> basta ajustar os caminhos de include/biblioteca do SDL2 no `Makefile`.
>
> The project currently targets **Windows** via
> [MSYS2](https://www.msys2.org/) / MinGW-w64. Porting to Linux or macOS
> requires only adjusting the SDL2 include/library paths in the `Makefile`.

### Instalando dependências / Installing dependencies (MSYS2)

```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-SDL2
```

---

## Compilação / Building

```bash
# Clone o repositório / Clone the repository
git clone https://github.com/your-username/logicsim.git
cd logicsim

# Compile o executável principal / Build the main executable
make

# Execute / Run
./logicsim.exe
```

### Rodando os testes / Running the tests

```bash
make test
./test_sim.exe
```

### Limpeza / Clean

```bash
make clean
```

---

## Como usar / Usage

### Velocidade de simulação / Simulation speed

Use os botões **SIM −** / **SIM +** na barra superior para navegar pelos
presets / Use the **SIM −** / **SIM +** buttons in the top bar to cycle through
presets:

`pausado/paused → 1 Hz → 2 → 5 → 10 → 25 → 60 → 120 → 500 → 1000 Hz`

### Salvar e carregar / Saving and loading

- **SAVE** — digite um nome e pressione Enter; o fluxo é gravado em
  `flows/<nome>.json` / enter a name and press Enter; the flow is written to
  `flows/<name>.json`
- **LOAD** — navegue pela pasta `flows/` e clique em um arquivo para
  carregá-lo / browse the `flows/` directory and click a file to load it
- **CLEAR** — redefine o canvas para um estado em branco / resets the canvas to
  a blank state

---

## Estrutura do projeto / Project structure

```
logicsim/
├── src/
│   ├── main.c        # Ponto de entrada, loop de eventos, handlers de UI
│   ├── sim.c         # Motor de simulação
│   ├── canvas.c      # Gerenciamento de nós, fios e pinos
│   ├── draw.c        # Renderização SDL2
│   └── persist.c     # Leitura/escrita JSON de componentes e fluxos
├── include/
│   ├── types.h       # Estruturas de dados (Node, Wire, Canvas, CompType, App)
│   ├── canvas.h
│   ├── draw.h
│   ├── sim.h
│   └── persist.h
├── components/       # Definições de componentes (JSON)
├── flows/            # Designs de circuitos salvos (JSON)
├── tests/
│   └── test_sim.c    # Testes unitários do motor de simulação
└── Makefile
```

---

## Licença / License

Este projeto não possui licença definida. Todos os direitos reservados ao autor.  
This project is currently unlicensed. All rights reserved by the author.
