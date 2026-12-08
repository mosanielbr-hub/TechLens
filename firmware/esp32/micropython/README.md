# TechLens ESP32-S3 — MicroPython

Esta pasta contém a implementação MicroPython do receptor UART e do servidor web do TechLens.

## Requisitos

- ESP32-S3 com firmware MicroPython para ESP32-S3.
- Módulos padrão machine, network, socket, time, json e gc.
- HUSKYLENS SEN0305 executando o firmware TechLens com saída do modo CORRIDA pela UART.

## Instalação

Copie main.py para a raiz do sistema de arquivos do ESP32-S3 usando Thonny ou mpremote. Reinicie a placa para iniciar automaticamente o servidor.

## Wi-Fi e painel

- SSID: TechLens
- Senha: fira-view
- Endereço: http://192.168.4.1/
- Endpoint JSON: /race
- Atualização do painel: 200 ms

O ESP32-S3 cria seu próprio ponto de acesso. Conecte o celular ou computador à rede TechLens e abra o endereço acima.

## UART

- UART: 2
- RX do ESP32-S3: GPIO18
- TX: desabilitado (-1), pois o enlace é unidirecional.
- Baudrate: 115200, 8N1
- HUSKYLENS IO35/TX → ESP32-S3 GPIO18/RX
- GND comum; níveis lógicos de 3,3 V.

O parser mantém o protocolo binário HK, versão 1, resposta 0x82, CRC-16/CCITT-FALSE e os IDs de resultado 1–8. O ESP32-S3 não captura nem recebe imagens e não executa processamento de visão.

## Compatibilidade e validação

O código foi escrito para MicroPython no ESP32-S3 e mantém o contrato de dados da implementação Arduino anterior. A validação de sintaxe em CPython não substitui a execução no MicroPython da placa. Confirme a inicialização da UART, criação do AP e recepção dos quadros no hardware antes de considerar a migração validada.

A implementação Arduino anterior permanece em ../src/main.cpp como referência de comparação; ela não é executada por esta versão MicroPython.
