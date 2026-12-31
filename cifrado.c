#include "cifrado.h"
EVP_PKEY *generarLlaveDH()
{
    EVP_PKEY *kp = NULL;
    EVP_PKEY_CTX *c = EVP_PKEY_CTX_new_from_name(NULL, "DH", NULL); //DH = diffie hellman, indica que algoritmo vamos a usar
    if(!c
        || EVP_PKEY_keygen_init(c) <= 0 //prepara el contexto para usar el algoritmo indicado
        || EVP_PKEY_CTX_set_group_name(c, "ffdhe2048") <= 0  //usando el grupo estándar RFC 7919 de 2048 bits, usa valores fijos seguros para p y q(valores publicos igualmente)
        || EVP_PKEY_generate(c, &kp) <= 0) //generar la llave kp con el contexto c
    {
        EVP_PKEY_CTX_free(c); //si falla libera el contexto y devuelve null
        return NULL;
    }
    EVP_PKEY_CTX_free(c); //aunque salga bien borra el contexto
    return kp;
}
//convertir estructura interna de EVP_PKEY a una serie de bytes para poder mandarla por socket
int empaquetarLlave(EVP_PKEY * llave, unsigned char ** buf)
{
    *buf = NULL;
    return i2d_PUBKEY(llave, buf); //i2d = internal to DER (der es un formato binario estandar)
}

EVP_PKEY *desempaquetarLlave(unsigned char * buf, int len) //convertir lo recibido en la estructura
{
    const unsigned char *ptr = buf;
    return d2i_PUBKEY(NULL, &ptr, len); //d2i = DER to internal
}
unsigned char *derivarSecreto(EVP_PKEY *priv, EVP_PKEY *recibido, size_t *out_len)
{
    EVP_PKEY_CTX *ctx = EVP_PKEY_CTX_new(priv, NULL); //crear contexto a partir de la llave privada (con esto identifica que es DH y el resto)
    if(!ctx || EVP_PKEY_derive_init(ctx) <= 0 || //inicializa el contexto para derivar el secreto compartido
        EVP_PKEY_derive_set_peer(ctx, recibido) <= 0 || //asocia la llave publica del otro lado
        EVP_PKEY_derive(ctx, NULL, out_len) <= 0) //NO DERIVA LA LLAVE, solo deja en out_len el tamaño del secreto (256 en caso de DH 2048bits)
    {
        EVP_PKEY_CTX_free(ctx);
        return NULL;
    }
    unsigned char *sec = OPENSSL_malloc(*out_len);//genera buffer del tamaño pedido (usamos el asignador de openssl en vez de solo malloc pq ?? algo de limpieza segura de secretos)
    if (!sec || EVP_PKEY_derive(ctx, sec, out_len) <= 0) //ahora si deriva el secreto y lo pone en sec
    {
        OPENSSL_free(sec);
        sec = NULL;
    }
    EVP_PKEY_CTX_free(ctx);
    return sec;
}
int generarClave(const unsigned char *sec, size_t sec_len, unsigned char *aes_key) //toma el secreto y genera una clave de 256 bits(para aes)
{
    EVP_KDF *kdf = EVP_KDF_fetch(NULL, "HKDF", NULL); //busca implementacion del algoritmo (en openssl los algoritmos no son parte fija del codigo, sino que los busca en ejecucion asi al cambiar no hay que recompilar el codigo)
    EVP_KDF_CTX *kctx = EVP_KDF_CTX_new(kdf); //genera contexto
    EVP_KDF_free(kdf); //??
    OSSL_PARAM params[] = {
        OSSL_PARAM_construct_utf8_string("digest", "SHA256", 0), //que use sha256 como funcion de hash
        OSSL_PARAM_construct_octet_string("key", (void *)sec, sec_len), //da secreto compartido como llave de entrada
        OSSL_PARAM_construct_octet_string("info", "dh-aes-key", 10), //agregar marca para evitar reutilizacion??
        OSSL_PARAM_construct_end() //fin de parametros, como \0 de strings pero mas falopa
    };
    int ok = EVP_KDF_derive(kctx, aes_key, 32, params); //deriva en si la key
    EVP_KDF_CTX_free(kctx);
    return ok;
}

//out tiene que ser de al menos (msg_len + 28) bytes, 12 por el IV y 16 x el TAG
//retorna la longitud total escrita en out o -1 si hay error
int aes_cifrar(const unsigned char *key, const unsigned char *msg, int msg_len, unsigned char *out)
{
    int len = 0, ciphertext_len = 0;
    unsigned char *iv = out; //IV es initialization vector (tmb llamado Nonce, number used once)
    //es un valor que hace que cada cifrado del mismo mensaje con la misma clave de diferente dependiendo del Nonce,
    //osea que si yo cifro "Hola" con la misma clave 2 veces con 2 IV diferentes el resultado va a ser diferente
    //esta hecho para que no se sepa si mandaste exactamente lo mismo 2 veces
    //hago que apunte a out pq ahi va a arrancar el paquete que va a tener (IV-MSJ-TAG) mas info de tag abajo
    unsigned char *ciphertext = out + 12;//como IV ocupa 12 bytes, que el texto cifrado arranque en out + 12
    unsigned char *tag = out + 12 + msg_len;//tag de autenticacion para saber si el mensaje lo modificaron

    //generar IV aleatorio de 12 bytes
    if(RAND_bytes(iv, 12) <= 0)
        return -1;

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new(); //generar contexto para lo que vamos a hacer(cifrar)
    if(!ctx)
        return -1;

    //inicializar aes256 con la llave de 32 bytes y el IV
    if(EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, iv) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }

    //cifrar el mensaje
    if(EVP_EncryptUpdate(ctx, ciphertext, &len, msg, msg_len) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    ciphertext_len = len;

    //finalizar cifrado (en GCM no escribe bytes extra pq no hay padding pero cierra el estado)
    if(EVP_EncryptFinal_ex(ctx, ciphertext + len, &len) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    ciphertext_len += len; //sumar algun byte que haya quedado para saber el tamaño (no deberia hacer falta)

    //extraer el Tag de autenticidad de 16 bytes al final del paquete
    if(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG, 16, tag) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }

    EVP_CIPHER_CTX_free(ctx);
    return 12 + ciphertext_len + 16;//tamaño del paquete listo para enviar
}
//out de al menos pkt_len - 28 bytes de capacidad
//retorna la longitud del mensaje original desencriptado, o -1 si fallo o fue alterado.
int aes_descifrar(const unsigned char *key, const unsigned char *pkt, int pkt_len, unsigned char *out)
{
    if (pkt_len < 28)
        return -1; //paquete incompleto, no alcanza ni siquiera para IV y TAG

    int len = 0, plaintext_len = 0;
    int ciphertext_len = pkt_len - 28;
    const unsigned char *iv = pkt; //primeros 12 bytes
    const unsigned char *ciphertext = pkt + 12;//mensaje cifrado en si
    const unsigned char *tag = pkt + 12 + ciphertext_len;//tag en los ultimos 16 bytes

    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    if (!ctx)
        return -1;

    //inicializar con la llave y el IV recibido
    if(EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), NULL, key, iv) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }

    //descifrar
    if(EVP_DecryptUpdate(ctx, out, &len, ciphertext, ciphertext_len) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    plaintext_len = len;

    //cargar tag esperado
    if(EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG, 16, (void *)tag) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }

    //verificar autenticidad, devuelve <= 0 si el Tag no coincide
    if (EVP_DecryptFinal_ex(ctx, out + len, &len) <= 0)
    {
        EVP_CIPHER_CTX_free(ctx);
        return -1;
    }
    plaintext_len += len;

    EVP_CIPHER_CTX_free(ctx);
    return plaintext_len;

}
