# Exportación de ThingsBoard

Configuración de ThingsBoard Cloud del S-PockShower (Guía paso a paso, apartado 4.9).

| Archivo | Qué es |
|---|---|
| `dashboard_s-pockshower.json` | Panel S-PockShower (Dashboards → Importar) |
| `panel_s-pockshower.png` | Captura del panel |
| `device_profile_s-pockshower.json` | Perfil del dispositivo |
| `rule_chain_root.json` | Cadena de reglas raíz |
| `rule_chain_telegram.json` | Cadena del aviso por Telegram |
| `alarm_rule_*.json` | Reglas de alarma (sin agua, filtro saturado, agua demasiado caliente, ducha en error) |
| `calculated_field_textos.json` | Campo calculado que traduce los códigos a texto |

La cadena de Telegram lleva `<TOKEN_BOT>` y `<CHAT_ID>` en lugar de los valores reales: sustituidlos al importarla.
