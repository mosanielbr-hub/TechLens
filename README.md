<div align="center">
  <img src="docs/images/hackylens-hero.png" alt="HackyLens" width="320">
  <h1>FIRA-Vision</h1>
  <p><strong>Firmware comunitário baseado no HackyLens para HUSKYLENS e Kendryte K210.</strong></p>
  <p>
    <a href="LICENSE"><img alt="Licença MIT herdada do projeto base" src="https://img.shields.io/badge/licen%C3%A7a-MIT-8bd5ca?style=flat-square"></a>
    <img alt="Kendryte K210" src="https://img.shields.io/badge/MCU-Kendryte%20K210-a6da95?style=flat-square">
  </p>
</div>

# Sobre o projeto

O FIRA-Vision é uma versão comunitária baseada no [HackyLens](https://github.com/aztechell/hackylens), firmware de código aberto para a HUSKYLENS. O objetivo é processar a pista na própria câmera e enviar ao ESP32 apenas os dados úteis para o robô.

O modo **Corrida** detecta as bordas e a linha tracejada, estima a trajetória central e transmite os resultados pela UART. A versão atual foi gravada na HUSKYLENS SEN0305 e no ESP32-S3; o receptor confirmou quadros válidos da câmera.

## Créditos e licenças

- **HackyLens**, por aztechell e colaboradores: licença MIT. Os avisos de copyright e licença do projeto base foram preservados.
- **Driver do sensor GC0328**: licença Apache 2.0; consulte `firmware/third_party/gc0328/LICENSE`.
- Bibliotecas e componentes incorporados mantêm seus próprios avisos e licenças.

A marca HUSKYLENS pertence aos seus respectivos titulares. Este é um projeto comunitário independente.

## Binários registrados

As imagens compiladas, hashes, diferenças e resultados de gravação estão na pasta [`version-control`](version-control/README.md). O firmware mais recente da câmera envia quadros contínuos; a página do ESP32-S3 recebeu mais de mil quadros sem erros de protocolo.

## Compilar

Consulte a documentação técnica e os scripts em `tools/` para dependências e comandos de compilação. A configuração confirmada para a câmera usa GC0328 pelo barramento I²C2, endereço `0x21`.

Os binários têm seus resultados de validação individuais registrados no histórico de versões.

## Compilação FIRA-Vision

A imagem atual de teste é compilada desativando o jogo Sky Glide: `py -3.13 tools\build_firmware.py full --board huskylens-sen0305 --disable-app sky-glide`. Requer CMake, dependências locais do SDK K210 e toolchain Kendryte configurados. O bin e o relatório da compilação estão em `version-control/`. O app CORRIDA reserva o slot de estado exigido pelo runtime (1 KiB).

## ESP32-S3 e página web

O firmware e as instruções do receptor UART e da página Wi-Fi estão em [`firmware/esp32`](firmware/esp32/README.md).

Para programar o ESP32-S3 com MicroPython e ler os resultados enviados pela câmera, veja a biblioteca especializada [`firmware/esp32/micropython`](firmware/esp32/micropython/README.md). O processamento das linhas continua executando em C na HUSKYLENS.

A versão atual com overlay visual do CORRIDA está registrada em `version-control/`; ela mostra as bordas e pinta a área entre pares reconhecidos.
