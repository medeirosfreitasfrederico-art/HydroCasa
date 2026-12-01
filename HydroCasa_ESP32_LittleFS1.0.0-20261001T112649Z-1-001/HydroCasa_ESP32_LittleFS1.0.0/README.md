# HydroCasa — ESP32 + 2 sensores de vazão + LittleFS

Projeto acadêmico de maquete residencial para monitoramento de consumo de água.

## Estrutura

- `HydroCasa.ino` — firmware do ESP32.
- `data/index.html` — painel.
- `data/style.css` — interface responsiva, futurista e tema claro/escuro.
- `data/app.js` — lógica, calendário, gráficos, alertas e contextualização.
- `data/README_LITTLEFS.txt` — instruções rápidas.

## Hardware sugerido

- ESP32 DevKit.
- 2 sensores de vazão Hall (ex.: YF-S201, se compatível com seu projeto).
- Tubos transparentes.
- Fonte/USB para o ESP32.
- MDF e recipiente transparente.

GPIO padrão:
- Sensor 1: GPIO 25
- Sensor 2: GPIO 26

## Atenção elétrica

Confirme a tensão do seu sensor. O ESP32 trabalha com lógica de 3,3 V nos GPIOs. Se o sinal do sensor puder chegar a 5 V, utilize adaptação de nível adequada.

## Calibração

O código começa com 450 pulsos/L para cada sensor como referência. Isso NÃO deve ser tratado como valor universal.

Faça uma calibração:
1. Passe um volume conhecido, por exemplo 1 L.
2. Conte os pulsos.
3. Repita algumas vezes.
4. Use uma média.
5. Altere `PULSES_PER_LITER_1` e `PULSES_PER_LITER_2`.

## Como instalar

1. Copie o sketch e seus cabeçalhos para uma pasta chamada `HydroCasa` e abra `HydroCasa.ino` no Arduino IDE.
2. Selecione sua placa ESP32.
3. Instale o core Arduino-ESP32 3.x.
4. Copie `DeviceSecrets.example.h` para `DeviceSecrets.h` ao lado do sketch. Preencha o SSID e a senha de Wi-Fi e configure uma senha aleatória exclusiva para o painel com pelo menos 24 caracteres.
5. Instale a extensão/ferramenta de upload do LittleFS para a sua versão do Arduino IDE.
6. Faça o upload da pasta `data` para o LittleFS.
7. Faça o upload do firmware.
8. Abra o Serial Monitor em 115200 baud.
9. Pegue o IP mostrado pelo ESP32.
10. Acesse o IP no navegador e informe o usuário `hydrocasa` e a senha do painel que você configurou.

Use o ESP32 em uma rede local confiável, sem expor a porta HTTP à internet. Veja as instruções de [segurança e publicação na Vercel](../../docs/reset-security.md).

## Como o calendário funciona

A data/hora usada pelo painel é a do computador/navegador. O ESP32 não precisa ter RTC para a organização visual do calendário.

A cada atualização:
- o ESP32 envia os pulsos/litros atuais;
- o navegador cria snapshots do dia;
- o navegador organiza os dados por `AAAA-MM-DD`;
- o navegador informa a data ao ESP32, que registra os volumes dos sensores em `/daily.csv` no máximo uma vez por minuto.

## Limitação importante

Se o navegador ficar totalmente fechado por muito tempo, ele não consegue registrar os snapshots desse período, porque a data/hora exigida pelo projeto vem do computador. Para uma versão de produção, seria possível adicionar RTC/NTP ao ESP32 e fazer o registro diário diretamente no dispositivo.

## Demonstração

Antes da apresentação:
- reinicie a placa para iniciar uma nova sessão de medição;
- deixe o site aberto;
- faça fluxos conhecidos em cada ramal;
- mostre os litros em tempo real;
- abra o Calendário;
- registre uma atividade como "Lavou o carro";
- mostre a diferença entre consumo bruto e contextualizado;
- provoque um fluxo maior para demonstrar o alerta.


## Correções de medição, histórico e conexão

Atualize o firmware, seus cabeçalhos e os arquivos de `data/` juntos.
O painel atualizado exige `device_id` e `session_id` em `/api/live`; firmware
antigo será tratado como resposta incompatível, sem registrar zeros fictícios.

- A vazão é calculada no ESP32 por diferença de pulsos e tempo real transcorrido,
  com atualização a partir de 1 segundo, independentemente das consultas HTTP.
- O volume diário acumula diferenças entre leituras. O limite de 250 snapshots
  afeta somente os pontos armazenados, não o total diário.
- A reinicialização muda a sessão de contagem. O painel preserva os totais
  observados e soma o volume observado na nova sessão quando ela pertence ao mesmo dia.
- O navegador persiste total e última leitura juntos em `hydrocasa_ledger_v2`.
  Totais antigos são migrados como parciais; perdas causadas pela versão antiga
  não podem ser reconstruídas automaticamente.
- O primeiro acesso estabelece uma referência. Na virada de dia, o intervalo
  entre a última leitura anterior e a primeira nova não é atribuído a um dia
  arbitrariamente. O painel identifica a coleta como parcial.
- Uma resposta válida de zero é uma leitura; ausência de dados aparece como `—`
  ou “Sem informação”. Falhas preservam a última leitura com indicação de horário.
- As requisições têm timeout de 5 segundos. Uma nova consulta é agendada 2 segundos
  após o ciclo anterior terminar.
- Erros HTTP, respostas inválidas e falhas de gravação são informados. O firmware
  informa quando não consegue abrir ou escrever o snapshot no LittleFS.

### Limitações que permanecem

Os contadores ainda ficam na RAM do ESP32. O consumo não observado antes de uma
queda de energia pode ser perdido. O CSV ainda depende do navegador e não é
importado automaticamente pelo painel. O histórico usa o relógio e o armazenamento
do navegador; use uma aba para a coleta, pois não há coordenação entre abas ou
sincronização entre dispositivos. O ESP32 mantém o CSV atual e a rotação anterior.

### Verificações de software

Na raiz do repositório, com Node.js e um compilador C++ disponíveis:

```sh
node --test tests/*.test.cjs
g++ -std=c++11 -Wall -Wextra -pedantic tests/flow_sample.cpp -o /tmp/hydrocasa-flow-test
/tmp/hydrocasa-flow-test
```

Os testes cobrem cálculo de vazão, intervalo variável, ausência de pulsos,
overflow dos contadores de tempo/pulsos, histórico longo, reset, reinicialização,
recarga, virada do dia, falhas HTTP, timeout, validação de leituras e serialização
entre consulta e reset. Não substituem a compilação para a placa e os ensaios físicos.

### Validação na placa, antes da apresentação

1. Compile para o modelo real de ESP32 e envie firmware e arquivos LittleFS.
2. Passe um volume conhecido por cada ramal e confira litros e vazão; depois
   interrompa o fluxo e confirme que a vazão volta a zero sem apagar o volume.
3. Mantenha a coleta por mais de 10 minutos e confirme que o total não diminui.
4. Recarregue o navegador, reinicie a placa e confira que o histórico observado permanece e a nova sessão é reconhecida. Verifique que, antes de entrar no painel, a API exige as credenciais.
5. Desconecte e reconecte a rede; confira a indicação de dados desatualizados
   e a retomada da coleta.
