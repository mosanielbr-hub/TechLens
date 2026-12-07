<div align="center">
  <img src="firmware/assets/techlens_logo.png" alt="TechLens" width="320">
  <h1>TechLens</h1>
  <p><strong>Firmware comunitário para visão computacional e carros autônomos na HUSKYLENS.</strong></p>
  <p>
    <a href="LICENSE"><img alt="Licença MIT herdada do projeto base" src="https://img.shields.io/badge/licen%C3%A7a-MIT-8bd5ca?style=flat-square"></a>
    <img alt="Kendryte K210" src="https://img.shields.io/badge/MCU-Kendryte%20K210-a6da95?style=flat-square">
  </p>
</div>

# Sobre o projeto

O TechLens é uma versão comunitária baseada no [HackyLens](https://github.com/aztechell/hackylens), firmware de código aberto para a HUSKYLENS. O objetivo é processar a pista na própria câmera e enviar ao ESP32 apenas os dados úteis para o robô.

O modo **Corrida** detecta as bordas e a linha tracejada, estima a trajetória central e transmite os resultados pela UART. Versões anteriores foram validadas na HUSKYLENS SEN0305 e no ESP32-S3. Esta atualização da interface e do logo foi compilada para as duas placas, mas ainda não foi gravada nem validada em hardware.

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

## Compilação TechLens

A imagem de teste da câmera é compilada desativando o jogo Sky Glide: `python tools\build_firmware.py full --board huskylens-sen0305 --disable-app sky-glide`. Requer CMake, dependências locais do SDK K210 e toolchain Kendryte configurados. O bin e o relatório da compilação estão em `version-control/`. O app CORRIDA reserva o slot de estado exigido pelo runtime (1 KiB).

## ESP32-S3 e página web

O firmware e as instruções do receptor UART e da página Wi-Fi estão em [`firmware/esp32`](firmware/esp32/README.md).

A versão atual com overlay visual do CORRIDA está registrada em `version-control/`; ela mostra as bordas e pinta a área entre pares reconhecidos.
