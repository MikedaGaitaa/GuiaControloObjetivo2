/*
 * funcaoLexica.h
 *
 *  Created on: Feb 23, 2026
 *      Author: gabri
 */

#ifndef INC_FUNCAOLEXICA_H_
#define INC_FUNCAOLEXICA_H_


//Protótipo da função (Declaração)
//Recebe:
// 1. A String original (cmd)
// 2. O array onde guardar os ponteiros (tokens)
// 3. O número máximo de tokens permitidos (max_tokens)
// 4. Os delimitadores a usar (delim)
//Retorna: O número de tokens encontrados (int)

int AnaliseLexica(char* cmd, char** tokens, int max_token, const char* delim);


#endif /* INC_FUNCAOLEXICA_H_ */
