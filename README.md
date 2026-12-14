<div align="center">
  <img src="firmware/assets/techlens_logo_roxa.png" alt="TechLens" width="320">
  <h1>TechLens</h1>
  <p><strong>Firmware comunitário para visão computacional e carros autônomos na HUSKYLENS.</strong></p>
  <p>
    <a href="LICENSE"><img alt="Licença MIT herdada do projeto base" src="https://img.shields.io/badge/licen%C3%A7a-MIT-8bd5ca?style=flat-square"></a>
    <img alt="Kendryte K210" src="https://img.shields.io/badge/MCU-Kendryte%20K210-a6da95?style=flat-square">
    <img alt="ESP32--S3 MicroPython" src="https://img.shields.io/badge/ESP32--S3-MicroPython-A855F7?style=flat-square">
    <img alt="Firmware version 0.9.0" src="https://img.shields.io/badge/firmware-v0.9.0-A855F7?style=flat-square">
  </p>
</div>

# Sobre o projeto

O TechLens é uma versão comunitária baseada no [HackyLens](https://github.com/aztechell/hackylens), firmware de código aberto para a HUSKYLENS. O objetivo é processar a pista na própria câmera e enviar ao ESP32-S3 apenas os dados úteis para o robô.

O modo **Corrida** detecta as bordas e a linha tracejada, estima a trajetória central e transmite os resultados pela UART. A HUSKYLENS SEN0305/Kendryte K210 executa a visão computacional; o ESP32-S3 recebe os resultados compactos, oferece conectividade Wi-Fi e apresenta a telemetria em uma página web.

## Arquitetura

- **HUSKYLENS / K210:** captura, processamento da pista e transmissão dos resultados pela UART.
- **ESP32-S3 / MicroPython:** recepção UART, servidor HTTP e painel de telemetria.
- **Enlace:** UART unidirecional, 115200 baud, 8N1, protocolo binário HK com CRC-16/CCITT-FALSE.
- **Interface web:** ponto de acesso Wi-Fi TechLens, painel em http://192.168.4.1/ e endpoint JSON /race.

O ESP32-S3 não recebe imagens e não executa o processamento de visão da câmera.

## Migração ESP32-S3 para MicroPython

A página Corrida e o receptor UART foram reimplementados em MicroPython em [firmware/esp32/micropython/main.py](firmware/esp32/micropython/main.py). A implementação mantém o contrato de telemetria da versão Arduino C++ anterior, incluindo os campos das bordas, tracejada, centro, curvatura, trajetória e contadores UART. O código Arduino original foi preservado em firmware/esp32/src/main.cpp como referência histórica.

A interface usa a identidade visual oficial TechLens: fundo #090711, painéis #11101A, roxo principal #A855F7, roxo claro #C084FC, roxo escuro #6D28D9 e texto #F5F3FF.

Consulte [firmware/esp32/README.md](firmware/esp32/README.md) para instalação e ligação elétrica. A migração está registrada no código e na documentação; a execução no ESP32-S3 físico ainda precisa ser validada.

## Créditos e licenças

- **HackyLens**, por aztechell e colaboradores: licença MIT. Os avisos de copyright e licença do projeto base foram preservados.
- **Driver do sensor GC0328**: licença Apache 2.0; consulte firmware/third_party/gc0328/LICENSE.
- Bibliotecas e componentes incorporados mantêm seus próprios avisos.

A marca HUSKYLENS pertence aos seus respectivos titulares. Este é um projeto comunitário independente.

## Binários registrados

As imagens compiladas, hashes, diferenças e resultados de gravação estão na pasta [version-control](version-control/README.md). Os binários registrados anteriormente correspondem às implementações compiladas naquelas datas; eles não representam a nova versão MicroPython.

## Flash and debug

Consulte o [tutorial de gravação da HUSKYLENS SEN0305](docs/FLASH_HUSKYLENS.md) para preparar o ambiente, baixar o artefato K210 correto e gravar o firmware pelo Windows PowerShell.

## Compilar e desenvolver

O firmware da HUSKYLENS/K210 continua sendo compilado pelos scripts em tools/. A implementação MicroPython do ESP32-S3 não é compilada pelo PlatformIO: copie firmware/esp32/micropython/main.py para a raiz do sistema de arquivos da placa usando Thonny ou mpremote.

Consulte [firmware/esp32/micropython/README.md](firmware/esp32/micropython/README.md) para os passos de instalação.
