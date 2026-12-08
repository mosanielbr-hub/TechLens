# Receptor ESP32-S3 TechLens e página Corrida

## Implementação atual: MicroPython

A implementação ativa do receptor UART e do servidor web está em [micropython/main.py](micropython/main.py). Copie esse arquivo para a raiz do sistema de arquivos do ESP32-S3 com Thonny ou mpremote e reinicie a placa.

A implementação anterior em Arduino C++ permanece em src/main.cpp apenas como referência histórica; ela não faz parte da execução MicroPython.

## Página e Wi-Fi

O ESP32-S3 cria uma rede Wi-Fi própria:

- Rede: TechLens
- Senha: fira-view
- Página: http://192.168.4.1/
- Endpoint de telemetria: /race

Conecte o celular ou PC à rede do ESP32-S3 e abra o endereço acima. A página consulta /race a cada 200 ms. O painel exibe borda esquerda, linha tracejada, borda direita, trajetória central, curvatura estimada e diagnóstico UART (quadros recebidos, quadros inválidos, bytes recebidos e idade do último quadro).

## UART entre as placas

Configuração: UART2, 115200 baud, 8N1, protocolo binário unidirecional. O MicroPython usa GPIO18 como RX e desabilita TX com tx=-1.

| HUSKYLENS SEN0305 | ESP32-S3 |
| --- | --- |
| IO35 / UART1 TX | GPIO18 / UART2 RX |
| GND | GND |

Use nível lógico de 3,3 V e GND comum. IO34 e GPIO17 ficam desconectados. A HUSKYLENS continua responsável por toda a captura e processamento da visão; o ESP32-S3 recebe somente coordenadas, estado da pista, curvatura e amostras da trajetória. Não há transmissão de frames ou imagens para o ESP32-S3.

O parser MicroPython mantém o enquadramento HK, versão 1, opcode 0x82, validação CRC-16/CCITT-FALSE e IDs 1–8 da implementação anterior. Quadros parciais são preservados e dados são considerados recentes por até 1000 ms.

## Identidade visual

A interface utiliza exclusivamente a paleta oficial TechLens:

| Uso | Cor |
| --- | --- |
| Fundo | #090711 |
| Painéis | #11101A |
| Roxo principal | #A855F7 |
| Roxo claro | #C084FC |
| Roxo escuro | #6D28D9 |
| Texto | #F5F3FF |

## Instalação

1. Instale firmware MicroPython compatível com ESP32-S3 na placa.
2. Abra firmware/esp32/micropython/main.py no Thonny.
3. Salve o arquivo no dispositivo com o nome main.py.
4. Reinicie o ESP32-S3.
5. Conecte-se ao Wi-Fi TechLens e abra http://192.168.4.1/.

A migração está registrada no repositório, mas o arquivo ainda precisa ser executado e validado na placa física. A compilação PlatformIO/Arduino anterior não valida a versão MicroPython.
