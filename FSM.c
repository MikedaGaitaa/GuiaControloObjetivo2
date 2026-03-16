/*
 * FSM.c
 *
 *  Created on: Mar 9, 2026
 *      Author: gabri
 */

#include <stdint.h>
#include <funcaoSintatica.h>
#include "tim.h"

// Variáveis Globais da Máquina de Estados
estado_sistema_t estado_atual = ESTADO_RESET;
volatile uint8_t motor_enabled = 0;
volatile uint16_t periodo_amostragem;

volatile uint8_t tipo_leitura = 0; // 0 = Posição (default), 1 = Vel, 2 = Ambas

/*
 * Retorna 1 se a transição foi feita com sucesso.
 * Retorna 0 se a transição foi bloqueada por regras de segurança.
 */
uint8_t MudarEstado(estado_sistema_t novo_estado) {

    // ---------------------------------------------------------
    // VALIDAÇÃO DE SEGURANÇA (Regras de Transição)
    // ---------------------------------------------------------
    // Proíbe passar do Estado 2 (Manual) diretamente para o Estado 3 (Auto)
    if (estado_atual == ESTADO_MANUAL && novo_estado == ESTADO_AUTO) {
        return 0; // Transição bloqueada!
    }

    // ---------------------------------------------------------
    // NOVO ESTADO
    // ---------------------------------------------------------
    estado_atual = novo_estado;

    // ---------------------------------------------------------
    // AÇÕES DE ENTRADA NO ESTADO
    // ---------------------------------------------------------
    switch (estado_atual) {

        case ESTADO_RESET:
            // Desativa pinos de atuação
        	motor_enabled = 0;
        	// HAL_GPIO_WritePin(PORT, ENABLE_PIN, GPIO_PIN_RESET);
        	// (Aqui também deves garantir que o duty cycle do PWM vai para 0)

        	// Limpeza das variáveis lógicas e configurações do utilizador
            periodo_amostragem = 10;
        	// tipo_leitura = 0; // 0 = apenas leitura de posição
            // inc_pos = 0;      // Reset da posição virtual a zero
        	// kp_global = 0; ki_global = 0; kd_global = 0; // Parâmetros PID a zero

            // Reconfiguração dura do Hardware (cálculo para o TIM6)
            // Impõe os 10 ms (100 Hz) na base de tempo de 10 kHz (ARR = 99)
            __HAL_TIM_SET_AUTORELOAD(&htim6, 99);
            __HAL_TIM_SET_COUNTER(&htim6, 0); // Evita falhas de sincronização no arranque

            // Transição Transitória
            // O guia dita que o estado 0 passa para o 1 após o reset ser concluído.
            MudarEstado(ESTADO_CONFIG);
            break;

        case ESTADO_CONFIG:
            // Ao entrar, o motor deve ser desativado por segurança
            motor_enabled = 0;
            // HAL_GPIO_WritePin(... ENABLE_PIN, RESET);

            // Subentende-se a limpeza dos somatórios do PID
            // reset_somatorios_pid();
            break;

        case ESTADO_MANUAL:
            // No modo manual, não forçamos o EN na entrada.
            // O utilizador é que decide quando ligar enviando o comando EN 1
            break;

        case ESTADO_AUTO:
            // No modo automático, o sistema liga o Enable (EN=1) e arranca o teste
            motor_enabled = 1;
            // HAL_GPIO_WritePin(... ENABLE_PIN, SET);
            // iniciar_algoritmo_pid();
            break;
    }

    return 1; // Transição efetuada com sucesso
}
