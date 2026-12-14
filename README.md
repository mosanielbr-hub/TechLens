<div align="center">
  <img src="firmware/assets/techlens_logo_roxa.png" alt="TechLens" width="320">
  <h1>TechLens</h1>
  <p><strong>Sistema de visão computacional e telemetria para robótica móvel com HUSKYLENS SEN0305.</strong></p>
  <p>
    <a href="LICENSE"><img alt="Licença MIT herdada do projeto base" src="https://img.shields.io/badge/licen%C3%A7a-MIT-8bd5ca?style=flat-square"></a>
    <img alt="Kendryte K210" src="https://img.shields.io/badge/MCU-Kendryte%20K210-a6da95?style=flat-square">
    <img alt="ESP32--S3 MicroPython" src="https://img.shields.io/badge/ESP32--S3-MicroPython-A855F7?style=flat-square">
    <img alt="Firmware version 0.9.0" src="https://img.shields.io/badge/firmware-v0.9.0-A855F7?style=flat-square">
  </p>
</div>

# 1. Visão geral

O **TechLens** é um firmware comunitário derivado do projeto [HackyLens](https://github.com/aztechell/hackylens), adaptado e expandido para a HUSKYLENS original (SEN0305, baseada no Kendryte K210). O projeto busca transformar a câmera em uma unidade embarcada de percepção para robôs, especialmente aplicações de corrida e navegação em pistas.

A câmera executa a captura e o processamento de visão. Quando o modo Corrida está ativo, ela identifica informações da pista, calcula referências geométricas e envia os resultados para um ESP32-S3. O ESP32-S3 funciona como receptor de telemetria e ponto de acesso Wi-Fi, permitindo acompanhar os dados em um navegador.

**Princípio central:** o processamento visual permanece na HUSKYLENS. O ESP32-S3 recebe dados numéricos compactos; não recebe vídeo ou frames e não substitui o processador de visão da câmera.

## 1.1 Objetivos

- Adaptar a experiência e a interface do firmware à identidade TechLens.
- Disponibilizar uma interface embarcada organizada para a tela 320 × 240 da HUSKYLENS.
- Executar o processamento de visão na própria câmera K210.
- Disponibilizar telemetria da corrida por UART.
- Exibir os dados recebidos em um painel web hospedado pelo ESP32-S3.
- Manter documentação, ferramentas de compilação e procedimento de gravação reproduzíveis.

## 1.2 Hardware de referência

| Componente | Função |
| --- | --- |
| HUSKYLENS SEN0305 | Câmera e unidade principal de processamento |
| Kendryte K210 | Executa o firmware, a captura e os algoritmos de visão |
| Sensor de imagem GC0328 | Captura da imagem utilizada pelo sistema |
| LCD 320 × 240 | Interface local da HUSKYLENS |
| ESP32-S3 | Recepção UART, ponto de acesso Wi-Fi e painel web |
| Computador Windows/Linux | Desenvolvimento, compilação e gravação do firmware |

A pinagem interna da câmera e os periféricos associados são descritos em `boards/huskylens-sen0305/board.toml`. Não confunda esses sinais internos com os pinos do conector externo.

# 2. Arquitetura do sistema

```mermaid
flowchart LR
    A[Sensor de imagem GC0328] --> B[HUSKYLENS / K210]
    B --> C[Captura e processamento de visão]
    C --> D[Resultados do modo Corrida]
    D -->|UART TX · 115200 · 3,3 V| E[ESP32-S3 · UART RX]
    E --> F[Parser HK e telemetria]
    F --> G[Servidor HTTP / JSON]
    G --> H[Celular ou computador via Wi-Fi]
    H --> I[Painel TechLens no navegador]
```

### Responsabilidades

**HUSKYLENS / Kendryte K210**
- Captura os frames da câmera.
- Executa os modos e os algoritmos de visão disponíveis no firmware.
- Renderiza a interface local no LCD.
- No modo Corrida, prepara os dados geométricos e a telemetria.
- Transmite os resultados pela UART externa.

**ESP32-S3 / MicroPython**
- Recebe o fluxo UART enviado pela HUSKYLENS.
- Localiza e valida os quadros do protocolo HK.
- Verifica o CRC e atualiza o último conjunto de dados válido.
- Cria uma rede Wi-Fi própria.
- Hospeda o painel web e o endpoint JSON `/race`.

**Celular ou computador**
- Conecta-se ao ponto de acesso criado pelo ESP32-S3.
- Abre o painel no navegador.
- Não precisa executar o processamento de visão.

## 2.1 Comunicação entre as placas

| Parâmetro | Configuração |
| --- | --- |
| Interface | UART unidirecional |
| Direção dos dados | HUSKYLENS → ESP32-S3 |
| Baudrate | 115200 |
| Formato serial | 8N1 |
| Protocolo | Binário HK, versão 1 |
| Validação | CRC-16/CCITT-FALSE |
| UART na HUSKYLENS | UART1 |
| UART no ESP32-S3 | UART2 |
| Recepção no ESP32-S3 | GPIO18 (RX) |
| Transmissão do ESP32-S3 | Desabilitada |

A implementação do receptor está em [firmware/esp32/micropython/main.py](firmware/esp32/micropython/main.py). A especificação do protocolo e os identificadores de dados devem ser consultados em [docs/EXTERNAL_LINK_PROTOCOL.md](docs/EXTERNAL_LINK_PROTOCOL.md) e no código do firmware; não altere um lado isoladamente.

# 3. Ligações elétricas (fiação)

## 3.1 HUSKYLENS ↔ ESP32-S3

A ligação documentada para o painel de telemetria utiliza somente três conexões:

| HUSKYLENS SEN0305 — conector externo | ESP32-S3 | Descrição |
| --- | --- | --- |
| IO35 / UART1 TX | GPIO18 / UART2 RX | Dados da câmera para o ESP32-S3 |
| GND | GND | Referência elétrica comum |
| IO34 / UART1 RX | **Não conectar** | Não é necessário no enlace unidirecional |

```text
HUSKYLENS SEN0305                  ESP32-S3
┌──────────────────┐              ┌──────────────────┐
│                  │              │                  │
│ IO35  (UART TX)  ├─────────────►│ GPIO18 (UART RX) │
│                  │              │                  │
│ GND              ├──────────────┤ GND              │
│                  │              │                  │
│ IO34  (UART RX)  │   sem fio    │                  │
└──────────────────┘              └──────────────────┘
```

**Cuidados elétricos**
- Os sinais UART devem trabalhar em nível lógico de **3,3 V**.
- Una os GND das duas placas para estabelecer uma referência comum.
- Não conecte TX com TX: o TX da HUSKYLENS vai ao RX do ESP32-S3.
- Não conecte IO34 ao ESP32-S3 nesta configuração unidirecional.
- Não use o pino de alimentação de uma placa para alimentar a outra sem verificar a tensão, a corrente disponível e o circuito de alimentação de cada módulo.
- Desligue as placas antes de alterar a fiação.

> Esta tabela descreve a ligação UART documentada pelo firmware do receptor. Ela não representa a pinagem completa da HUSKYLENS nem uma ligação de alimentação entre as placas.

## 3.2 Pinagem interna da HUSKYLENS

A configuração de hardware da placa está centralizada em [boards/huskylens-sen0305/board.toml](boards/huskylens-sen0305/board.toml). Alguns sinais definidos ali:

| Função | Sinal K210 |
| --- | ---: |
| LCD — DC | IO18 |
| LCD — CS | IO19 |
| LCD — SCLK | IO20 |
| LCD — MOSI | IO21 |
| LCD — RESET | IO22 |
| LCD — backlight | IO24 |
| Botão esquerdo | IO39 |
| Botão OK | IO38 |
| Botão direito | IO37 |
| Botão voltar | IO36 |
| Câmera — SCCB SCL | IO40 |
| Câmera — SCCB SDA | IO41 |
| Câmera — RESET | IO42 |
| Câmera — VSYNC | IO43 |
| Câmera — PWDN | IO44 |
| Câmera — HREF | IO45 |
| Câmera — XCLK | IO46 |
| Câmera — PCLK | IO47 |
| UART externa — RX | IO34 |
| UART externa — TX | IO35 |

Esses são roteamentos definidos pelo BSP para os periféricos da placa. **Não são instruções para soldar ou ligar componentes externos**: LCD e câmera já fazem parte do conjunto HUSKYLENS.

# 4. Instalação e utilização

Há dois firmwares separados: um para a HUSKYLENS/K210 e outro para o ESP32-S3. Cada um deve ser instalado no hardware correspondente.

## 4.1 Gravar o firmware na HUSKYLENS

O arquivo `.bin` do K210 **não deve ser gravado no ESP32-S3**.

1. Abra [GitHub Actions](https://github.com/mosanielbr-hub/TechLens/actions).
2. Entre em uma execução bem-sucedida de **Build TechLens Firmware**.
3. Confirme que o job **HUSKYLENS SEN0305 (K210)** terminou com sucesso.
4. Baixe o artefato de firmware correspondente e extraia o ZIP.
5. Coloque `hackylens-full.bin` na raiz do repositório, ao lado da pasta `tools`.
6. Instale a dependência serial:

```powershell
python -m pip install pyserial
```

7. Liste as portas seriais disponíveis:

```powershell
python tools/hkflash.py list
```

8. Feche Thonny, monitores seriais e qualquer programa que esteja usando a porta da câmera.
9. Grave o firmware, substituindo `COM3` pela porta identificada:

```powershell
python tools/hkflash.py flash ".\hackylens-full.bin" --board huskylens-sen0305 --port COM3 --allow-missing-sidecar
```

10. Aguarde a ferramenta concluir. Não desconecte o cabo durante a gravação.

Se a entrada automática no BootROM falhar, consulte o procedimento manual no tutorial específico. Não use `--erase` no fluxo normal e não considere `--verify` uma leitura de retorno da flash.

**Tutorial completo:** [docs/FLASH_HUSKYLENS.md](docs/FLASH_HUSKYLENS.md).

## 4.2 Instalar o MicroPython no ESP32-S3

A implementação ativa do ESP32-S3 está em `firmware/esp32/micropython/main.py`.

1. Instale na placa um firmware MicroPython compatível com ESP32-S3.
2. Conecte o ESP32-S3 ao computador por USB.
3. Abra o arquivo `firmware/esp32/micropython/main.py` no Thonny.
4. Selecione o interpretador MicroPython (ESP32) e a porta serial correta.
5. Salve o arquivo **na placa**, na raiz do sistema de arquivos, com o nome `main.py`.
6. Reinicie o ESP32-S3.

O arquivo `main.py` inicia o receptor UART e o ponto de acesso Wi-Fi. A implementação Arduino C++ anterior, em `firmware/esp32/src/main.cpp`, foi mantida como referência histórica; ela não é a implementação executada pelo procedimento MicroPython atual.

**Tutorial e detalhes:** [firmware/esp32/micropython/README.md](firmware/esp32/micropython/README.md) e [firmware/esp32/README.md](firmware/esp32/README.md).

## 4.3 Abrir o painel de telemetria

Depois de iniciar o ESP32-S3:

1. No celular ou computador, procure a rede Wi-Fi **TechLens**.
2. Conecte usando a senha **fira-view**.
3. Abra o navegador e acesse **http://192.168.4.1/**.
4. Entre no modo Corrida da HUSKYLENS e verifique se os dados UART chegam ao painel.

| Item | Valor |
| --- | --- |
| SSID | `TechLens` |
| Senha | `fira-view` |
| Endereço do painel | `http://192.168.4.1/` |
| Endpoint JSON | `http://192.168.4.1/race` |
| Atualização da página | 200 ms |

O painel apresenta as informações de borda esquerda, linha tracejada, borda direita, trajetória central, curvatura estimada e diagnóstico da UART. Se não houver dados recentes, os valores são marcados como indisponíveis; isso ajuda a distinguir ausência de telemetria de uma leitura válida igual a zero.

# 5. Interface e identidade visual

O TechLens utiliza uma identidade visual fixa em preto e roxo. A paleta não possui seletor de cor.

| Aplicação | Cor |
| --- | --- |
| Fundo | `#090711` |
| Painéis | `#11101A` |
| Roxo principal | `#A855F7` |
| Roxo claro | `#C084FC` |
| Roxo escuro | `#6D28D9` |
| Texto | `#F5F3FF` |

A tela local da HUSKYLENS tem resolução de referência de **320 × 240 pixels**. Os botões físicos disponíveis no conjunto são esquerdo, direito, OK e voltar. A configuração de seus sinais está no descritor da placa.

# 6. Desenvolvimento e compilação

## 6.1 Firmware K210

O firmware da HUSKYLENS é desenvolvido em C/C++ sobre o SDK e as camadas de hardware do K210. A compilação automatizada é realizada pelos workflows do GitHub Actions.

- Abra [Actions](https://github.com/mosanielbr-hub/TechLens/actions).
- Selecione **Build TechLens Firmware**.
- Consulte o job **HUSKYLENS SEN0305 (K210)**.
- Baixe o artefato produzido pela execução desejada.

O artefato deve corresponder ao commit e ao alvo que serão instalados. Não utilize um binário antigo apenas porque possui o mesmo nome.

## 6.2 Firmware ESP32-S3

O ESP32-S3 utiliza MicroPython na implementação atual. Para alterar o receptor ou o painel web, edite:

`firmware/esp32/micropython/main.py`

Depois, copie o arquivo atualizado para a raiz do sistema de arquivos do ESP32-S3 e reinicie a placa. O teste de sintaxe automatizado não substitui a validação no hardware físico.

## 6.3 Cuidados ao modificar o projeto

- Preserve o contrato do protocolo UART nos dois firmwares.
- Mantenha a configuração serial em 115200 baud, 8N1, salvo se ambos os lados forem atualizados em conjunto.
- Preserve a validação CRC-16/CCITT-FALSE.
- Não mova o processamento de visão para o ESP32-S3: ele é responsabilidade do K210.
- Não trate a validação de sintaxe MicroPython como prova de funcionamento no ESP32-S3.
- Ao alterar pinagem, confira o descritor da placa e a ligação física antes de testar.
- Não declare um recurso como validado em hardware sem teste na placa real.

# 7. Estrutura do repositório

| Caminho | Conteúdo |
| --- | --- |
| `boards/huskylens-sen0305/` | Descritor e configuração de hardware da HUSKYLENS SEN0305 |
| `firmware/src/` | Código-fonte principal do firmware K210 |
| `firmware/include/` | Interfaces e cabeçalhos do firmware |
| `firmware/targets/` | Configurações específicas de alvos de firmware |
| `firmware/esp32/micropython/` | Receptor UART e painel web MicroPython do ESP32-S3 |
| `firmware/esp32/src/` | Implementação Arduino anterior, preservada como referência |
| `firmware/assets/` | Logo e recursos visuais |
| `firmware/third_party/` | Dependências de terceiros e seus avisos de licença |
| `docs/` | Arquitetura, protocolos, tutoriais e documentação técnica |
| `isp_stub/` | ISP stub usado no procedimento de gravação da HUSKYLENS |
| `tools/` | Ferramentas de desenvolvimento, validação e gravação |
| `tests/` | Testes automatizados |
| `version-control/` | Registro de binários, hashes e histórico de versões |

# 8. Documentação e tutoriais

Os documentos abaixo aprofundam partes específicas do projeto. O README é o ponto de entrada; os documentos técnicos continuam sendo a referência detalhada de cada subsistema.

### Instalação e operação
- [Gravar firmware na HUSKYLENS SEN0305](docs/FLASH_HUSKYLENS.md) — ambiente, artefato, porta COM, comandos e solução de problemas.
- [ESP32-S3: receptor e painel](firmware/esp32/README.md) — comunicação, Wi-Fi, telemetria e instalação.
- [ESP32-S3 MicroPython](firmware/esp32/micropython/README.md) — requisitos e implantação de `main.py`.

### Arquitetura e protocolos
- [Arquitetura do firmware](docs/ARCHITECTURE.md).
- [Protocolo External Link](docs/EXTERNAL_LINK_PROTOCOL.md).
- [Protocolo HMPY](docs/HMPY_PROTOCOL.md).
- [API MicroPython](docs/MICROPYTHON_API.md).

### Hardware, modelos e desenvolvimento
- [Descritor da HUSKYLENS SEN0305](boards/huskylens-sen0305/board.toml).
- [Guia de Maix Cube](docs/MAIX_CUBE.md) — documentação de uma placa alternativa; não confundir seus procedimentos com a gravação da HUSKYLENS.
- [Modelos de IA](docs/AI_MODELS.md).
- [Orçamento de memória](docs/RAM_BUDGET.md).
- [Roadmap](docs/ROADMAP.md).
- [Registro de versões e binários](version-control/README.md).

# 9. Estado de validação e limitações

O repositório contém código, ferramentas, documentação e verificações automatizadas para os alvos descritos. Isso não significa que toda combinação de firmware, câmera, ESP32-S3, fiação e robô tenha sido validada fisicamente.

Em particular:
- A compilação bem-sucedida do K210 confirma a geração do artefato para o alvo selecionado, não o funcionamento de todos os recursos em uma câmera real.
- A checagem de sintaxe do MicroPython não substitui o teste no ESP32-S3 físico.
- A comunicação UART deve ser verificada com as duas placas ligadas e conectadas conforme a tabela deste README.
- A página web depende de o ESP32-S3 iniciar o ponto de acesso e receber quadros válidos da HUSKYLENS.
- A integração final com motores, direção ou controlador do robô depende do hardware e do software de controle utilizados pelo projeto do robô.

# 10. Créditos, licenças e avisos

- **HackyLens**, por aztechell e colaboradores: licença MIT. Os avisos de copyright e licença do projeto base foram preservados.
- **Driver do sensor GC0328:** licença Apache 2.0; consulte `firmware/third_party/gc0328/LICENSE`.
- Bibliotecas, SDKs e componentes incorporados mantêm seus próprios avisos e licenças.
- HUSKYLENS é uma marca de seus respectivos titulares. TechLens é um projeto comunitário independente e não representa uma versão oficial do fabricante.

---

<p align="center"><strong>TechLens — visão embarcada, telemetria e robótica.</strong></p>
