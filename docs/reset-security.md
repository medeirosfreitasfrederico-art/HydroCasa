# Segurança do HydroCasa

## ESP32 na rede local

Grave o firmware atualizado e envie os arquivos de `data/` para o LittleFS na mesma atualização. O firmware só inicia o Wi-Fi e o servidor quando a configuração local inclui uma senha de Wi-Fi e uma senha distinta de pelo menos 24 caracteres para o painel. Use uma senha aleatória exclusiva e guarde `DeviceSecrets.h` fora do Git. O binário gravado no ESP32 contém as credenciais locais, então mantenha-o privado. Se alguma senha antiga do firmware ainda estiver em uso, troque-a no roteador. O histórico Git pode manter cópias dela.

O painel e as rotas de medição, configuração e histórico exigem o usuário `hydrocasa` e a senha do painel por HTTP Digest. O ESP32 usa HTTP. Mantenha-o numa rede local confiável e isolada, sem redirecionamento de portas ou proxy público. HTTP Digest autentica o acesso, mas o tráfego e as medições continuam sem criptografia.

O firmware não registra uma rota de reset remoto. **Zerar dados deste navegador** afeta apenas o armazenamento local. Reiniciar a placa inicia uma nova sessão de contagem, e o painel preserva as medições já observadas no navegador.

As gravações do histórico usam a data validada do navegador e os pulsos medidos no ESP32. O dispositivo grava no máximo uma vez por minuto e mantém um CSV atual e um anterior. Uma gravação que ultrapassaria 64 KiB troca o arquivo atual pelo anterior. Baixe os arquivos autenticados em `/api/daily.csv` e `/api/daily.previous.csv` antes que a próxima rotação substitua o anterior. Preserve os arquivos antigos antes de atualizar a partição LittleFS. Inspecione CSVs gerados com firmware antigo como texto, pois as datas antigas aceitavam conteúdo sem validação.

## Painel público na Vercel

Defina como **Root Directory** do projeto a pasta `HydroCasa_ESP32_LittleFS1.0.0-20261001T112649Z-1-001/HydroCasa_ESP32_LittleFS1.0.0/data`. O `vercel.json` dessa pasta configura o build estático, publica o diretório `dist` e aplica os cabeçalhos de segurança. Mantenha o site público em modo de demonstração, sem redirecionar `/api/*` para dispositivos.

O build publica arquivos de interface e exclui testes, arquivos ocultos, firmware e configurações. Os hashes `sha256-` em `script-src` correspondem ao conteúdo exato dos scripts inline de `index.html` e `simulador.html`. Se alterar um desses scripts, atualize seu hash em `vercel.json` e execute `node tests/ui-smoke.cjs` com Playwright antes de publicar.

Após o deploy, confira os cabeçalhos na página inicial, a abertura do simulador e a ausência de firmware, credenciais e rotas de administração no domínio público.
