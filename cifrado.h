#ifndef CIFRADO_H_INCLUDED
#define CIFRADO_H_INCLUDED
#include <openssl/evp.h>
#include <openssl/core_names.h>
#include <openssl/bn.h>
#include <openssl/rand.h>
#include <openssl/kdf.h>
#include <openssl/x509.h>
#include <winsock2.h>
#include <openssl/param_build.h>
#define DH_RAW_LEN 256 // ffdhe2048
/*
    EVP_PKEY contiene info sobre la/las llaves en cualquier algoritmo
    EVP_PKEY_CTX contiene info sobre el contexto
*/
/*
    flujo para usar DH
    1) EVP_PKEY * keyPropia = generarLlaveDH(), verificar x null
    2) char msj[TAM_MAX] (creo que eran 256 bytes lo necesario)
       int tam = empaquetarLlave(keyPropia, &msj)
    3) recibir llave del otro, imaginar que esta en char msj[TAM_MAX]
       EVP_PKEY * keyOtro = desempaquetarLlave(msj, tamMsj)
    4) size_t tamSec
       char * secreto = derivarSecreto(keyPropia, keyOtro, &tamSec), hay que hacer OPENSSL_free(secreto) en algun momento
       char clave[33]
       int r = generarClave(secreto, tamSec, clave). si r<= 0 entonces paso algo, sino todo bien

       hay que limpiar:
       EVP_PKEY_free(keyPropia); cuando ya derive el secreto
       EVP_PKEY_free(keyOtro); cuando ya derive el secreto
       OPENSSL_free(buf); cuando derive el secreto
       OPENSSL_clear_free(secreto, tamSec); //cuando genere la clave
       OPENSSL_cleanse(clave, 32); al desconectar al usuario o cerrar el socket
*/
/*
    flujo para usar aes
    1) char texto[TAM_MAX]
       char msj[TAM_MAX + 28]
       aes_cifrar(clave, texto, tamTexto, msj)
    2) aes_descifrar(clave, msj, tamMsj, texto)
*/
EVP_PKEY *generarLlaveDH();
int empaquetarLlave(EVP_PKEY * llave, unsigned char ** buf);
EVP_PKEY *desempaquetarLlave(unsigned char * buf, int len);
unsigned char *derivarSecreto(EVP_PKEY *priv, EVP_PKEY *recibido, size_t *out_len);
int generarClave(const unsigned char *sec, size_t sec_len, unsigned char *aes_key);

int aes_cifrar(const unsigned char *key, const unsigned char *msg, int msg_len, unsigned char *out);
int aes_descifrar(const unsigned char *key, const unsigned char *pkt, int pkt_len, unsigned char *out);

int enviar_frame(SOCKET skt, const unsigned char *buf, uint32_t len);
int recv_exacto(SOCKET skt, unsigned char *buf, size_t len);
int recibir_frame(SOCKET skt, unsigned char *buf, size_t cap, uint32_t *out_len);
int dh_pub_a_raw256(EVP_PKEY *key, unsigned char out[DH_RAW_LEN]);
EVP_PKEY *dh_raw256_a_pub_key(const unsigned char raw[DH_RAW_LEN]);


#endif // CIFRADO_H_INCLUDED
