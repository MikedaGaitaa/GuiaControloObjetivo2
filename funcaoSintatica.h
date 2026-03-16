/*
 * funcaoSintatica.h
 *
 *  Created on: Feb 23, 2026
 *      Author: gabri
 */

#ifndef INC_FUNCAOSINTATICA_H_
#define INC_FUNCAOSINTATICA_H_

#include <stdint.h>

//Definição dos IDs dos Comandos (para o switch)
typedef enum {

	//-------------------------------------------------------//
	CMD_PWM,
	CMD_CS,       // Control System (Muda de Estado)
	CMD_EN,       // Enable dos Motores
    CMD_HW,       // Período de amostragem
	CMD_RT,       // Configuração do tipo de leitura
    CMD_R,        // Leitura de amostras
	CMD_RESPOS,   // Reinicialização da posição 0
    CMD_PID,      // Configuração de variáveis PID
	//-------------------------------------------------------//

	CMD_UNKNOWN, // Comando desconhecido

} cmd_id_t;

// Definição dos Códigos de Erro (para o retorno)
typedef enum {
	SINTAXE_OK,             // 0: Tudo perfeito
	ERRO_CMD_DESCONHECIDO,  // 1: Comando não existe no dicionário
	ERRO_NUM_ARGS,          // 2: Faltam ou sobram argumentos (ex: escrever só "CS")
	ERRO_ARG_FORMATO,       // 3: Escreveu letras onde deviam estar números
    ERRO_ARG_LIMITES,       // 4: Valores fora do limite (ex: PWM 200, HW -5)
    ERRO_ESTADO_PROIBIDO,   // 5: O comando existe, mas está bloqueado no estado atual
    ERRO_TRANSICAO_FSM      // 6: A máquina de estados bloqueou a mudança (ex: ir do 2 para o 3)
} sintaxe_erro_t;

typedef enum {
    ESTADO_RESET = 0,
    ESTADO_CONFIG = 1,
    ESTADO_MANUAL = 2,
    ESTADO_AUTO = 3
} estado_sistema_t;

// ------------Protótipos das funções--------------

//IdentificarComando: Traduz a string do comando recebido (ex: 'MR') para o seu identificador numérico único (ID)
cmd_id_t IdentificarComando(char* token_cmd);

//AnaliseSintatica: Valida se a sequência de tokens respeita a estrutura gramatical do comando identificado,
//verificando a quantidade e o formato dos argumentos,
//e retorna o código de estado correspondente.
sintaxe_erro_t AnaliseSintatica(char** tokens, int n_tokens);

uint8_t MudarEstado(estado_sistema_t novo_estado);

#endif /* INC_FUNCAOSINTATICA_H_ */
