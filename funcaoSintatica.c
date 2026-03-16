/*
 * funcaoSintatica.c
 *
 *  Created on: Feb 23, 2026
 *      Author: gabri
 */

#include <comandos.h>
#include <string.h>
#include <ctype.h>
#include "funcaoSintatica.h"
#include "gpio.h"
#include "comandos.h"
#include <stdlib.h>
#include "tim.h"

extern estado_sistema_t estado_atual;
volatile extern uint8_t motor_enabled;
volatile extern uint16_t periodo_amostragem;

extern volatile uint8_t tipo_leitura;

// Variáveis de controlo do comando R
volatile uint8_t estado_leitura = 0;      // 0 = Parado, 1 = Contínuo, 2 = Limitado
volatile uint16_t amostras_restantes = 0; // Quantidade de amostras a imprimir
volatile uint8_t flag_nova_amostra = 0;   // A bandeira que a ISR_T vai levantar

// Recebe String -> Devolve ID numérico
cmd_id_t IdentificarComando(char* token_cmd) {
    if (token_cmd == NULL) return CMD_UNKNOWN;

    //---------------------------------------------//
    if (strcmp(token_cmd, "CS") == 0) return CMD_CS;
    if (strcmp(token_cmd, "EN") == 0) return CMD_EN;
	if (strcmp(token_cmd, "HW") == 0) return CMD_HW;
    if (strcmp(token_cmd, "RT") == 0) return CMD_RT;
    if (strcmp(token_cmd, "R") == 0) return CMD_R;
    if (strcmp(token_cmd, "PWM") == 0) return CMD_PWM;
    if (strcmp(token_cmd, "RESPOS") == 0) return CMD_RESPOS;
    if (strcmp(token_cmd, "PID") == 0) return CMD_PID;
    //---------------------------------------------//

    return CMD_UNKNOWN;
}


sintaxe_erro_t AnaliseSintatica(char** tokens, int n_tokens) {
    if (n_tokens == 0) return SINTAXE_OK; // Linha vazia, ignorar

    //Obter o ID do comando
    cmd_id_t cmd = IdentificarComando(tokens[0]);

    //Switch para validar regras específicas de cada comando
    switch (cmd) {

    case CMD_CS:

			if (n_tokens != 2) return ERRO_NUM_ARGS;

			int estado_pedido = atoi(tokens[1]);

			// Proteção básica: o estado pedido tem de existir
			if (estado_pedido < 0 || estado_pedido > 3) return ERRO_ARG_LIMITES;

			// Tenta mudar de estado
			if (MudarEstado((estado_sistema_t)estado_pedido) == 0) {
			// Se a função MudarEstado retornar 0, significa que a FSM bloqueou a ação
			return ERRO_TRANSICAO_FSM;
			}
			break;

    case CMD_EN:
            // Regra de Estado: Só funciona no Manual (2) e Auto (3)
            if (estado_atual != ESTADO_MANUAL && estado_atual != ESTADO_AUTO) {
                return ERRO_ESTADO_PROIBIDO;
            }
            if (n_tokens != 2) return ERRO_NUM_ARGS;

            int en_val = atoi(tokens[1]);
            if (en_val < 0 || en_val > 1) return ERRO_ARG_LIMITES;

            motor_enabled = en_val;

            // Regra de Segurança: Se estamos no Auto e fazemos EN 0, regressa à configuração
            if (estado_atual == ESTADO_AUTO && motor_enabled == 0) {
                MudarEstado(ESTADO_CONFIG);
            }
            break;

    case CMD_HW:
            // Regra de Estado: Só funciona na Configuração (1)
            if (estado_atual != ESTADO_CONFIG) return ERRO_ESTADO_PROIBIDO;

            if (n_tokens != 2) return ERRO_NUM_ARGS;

            int hw_val = atoi(tokens[1]);
            // Limites definidos no guia (1 a 1000 ms)
            if (hw_val < 1 || hw_val > 1000) return ERRO_ARG_LIMITES;

            // Atualizar a variável global para uso na ISR_T
            periodo_amostragem = hw_val;

            // Calcular o novo Auto-Reload Register (ARR)
            // Fórmula: (Tempo_ms * Frequencia_do_Timer_em_kHz) - 1
            // Como fixámos o PSC para dar 10 kHz (10 ticks por ms), multiplicamos por 10.
            uint32_t novo_arr = (hw_val * 10) - 1;

            //  Atualizar o hardware dinamicamente usando a macro da HAL
            __HAL_TIM_SET_AUTORELOAD(&htim6, novo_arr);

            // Reset ao contador atual
            // Evita que, se o novo ARR for menor que a contagem atual,
            // o timer fique perdido até dar a volta completa aos 16 bits.
            __HAL_TIM_SET_COUNTER(&htim6, 0);
            break;

    case CMD_RT:
            if (estado_atual != ESTADO_CONFIG) return ERRO_ESTADO_PROIBIDO;
            if (n_tokens != 2) return ERRO_NUM_ARGS;

            int rt_val = atoi(tokens[1]);
            if (rt_val < 0 || rt_val > 2) return ERRO_ARG_LIMITES;

            // Guarda a preferência na variável global
            tipo_leitura = rt_val;
            break;

    case CMD_PWM:
            if (estado_atual != ESTADO_CONFIG && estado_atual != ESTADO_MANUAL) return ERRO_ESTADO_PROIBIDO;
            if (n_tokens != 2) return ERRO_NUM_ARGS;

            int pwm_val = atoi(tokens[1]);
            if (pwm_val < -100 || pwm_val > 100) return ERRO_ARG_LIMITES;

            // duty_cycle_global = pwm_val; // A usar no Objetivo 3
            //NÃO ESQUECER QUE SE USA TECLAS PARA INCREMENTAR OU DECREMENTAR 5
            break;

    case CMD_RESPOS:
            // Regra de Estado: Config e Manual
            if (estado_atual != ESTADO_CONFIG && estado_atual != ESTADO_MANUAL) {
                return ERRO_ESTADO_PROIBIDO;
            }

            // Tem de ser apenas "RESPOS" e mais nada
            if (n_tokens != 1) return ERRO_NUM_ARGS;

            // Ação futura (Objetivo 2):
            // reset_contador_encoder();
            break;

    case CMD_R:
    	// Regra de Estado: Apenas no Manual
    	            if (estado_atual != ESTADO_MANUAL) return ERRO_ESTADO_PROIBIDO;

    	            // Pode ter 2 (ex: R 1) ou 3 tokens (ex: R 2 250)
    	            if (n_tokens < 2 || n_tokens > 3) return ERRO_NUM_ARGS;

    	            int modo_r = atoi(tokens[1]);

    	            // Valida o modo (0=Parar, 1=Contínuo, 2=Limitado)
    	            if (modo_r < 0 || modo_r > 2) return ERRO_ARG_LIMITES;

    	            if (modo_r == 2) {
    	                // Modo limitado exige obrigatoriamente 3 tokens
    	                if (n_tokens != 3) return ERRO_NUM_ARGS;

    	                int num_amostras = atoi(tokens[2]);

    	                // O guia impõe um limite máximo de 1000 amostras
    	                if (num_amostras <= 0 || num_amostras > 1000) return ERRO_ARG_LIMITES;

    	                amostras_restantes = num_amostras;
    	                estado_leitura = 2;

    	            } else if (modo_r == 1) {
    	                // Modo contínuo não pode ter 3º token
    	                if (n_tokens != 2) return ERRO_NUM_ARGS;
    	                estado_leitura = 1;

    	            } else if (modo_r == 0) {
    	                // Modo parar não pode ter 3º token
    	                if (n_tokens != 2) return ERRO_NUM_ARGS;
    	                estado_leitura = 0; // Para imediatamente a amostragem
    	            }
            break;

    case CMD_PID:
            // Regra de Estado: Apenas Configuração
            if (estado_atual != ESTADO_CONFIG) return ERRO_ESTADO_PROIBIDO;

            if (n_tokens != 4) return ERRO_NUM_ARGS;

            // Extração com atof para suportar casas decimais
            float kp = atof(tokens[1]);
            float ki = atof(tokens[2]);
            float kd = atof(tokens[3]);

            // Análise crítica de segurança: Num motor CC simples, ganhos negativos
            // causam instabilidade no sistema (realimentação positiva). Devemos bloquear.
            if (kp < 0 || ki < 0 || kd < 0) return ERRO_ARG_LIMITES;

            // Guardar nas globais para o Objetivo 4
            // kp_global = kp;
            // ki_global = ki;
            // kd_global = kd;
            break;

    case CMD_UNKNOWN:
        return ERRO_CMD_DESCONHECIDO;

    }

    return SINTAXE_OK;
}
