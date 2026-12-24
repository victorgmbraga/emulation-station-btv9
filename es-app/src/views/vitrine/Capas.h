#pragma once
#ifndef ES_APP_VIEWS_VITRINE_CAPAS_H
#define ES_APP_VIEWS_VITRINE_CAPAS_H

#include "resources/ResourceManager.h"
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// BTV9: imagens da vitrine. Uma linha de execução lê e reduz o PNG; o desenho nunca espera por ela.
// O ajuste usa média por área: os pixels do jogo ficam uniformes mesmo quando a escala não é inteira.
class Capas : public IReloadable
{
public:
	enum Modo
	{
		ORIGINAL, // sem ajuste (ampliada pela GPU em escala inteira)
		COBRIR,   // preenche w x h, cortando a sobra (telas 4:3 são ajustadas à proporção da TV antiga, sem corte)
		CABER     // inteira dentro de w x h, com transparência em volta
	};

	struct Capa
	{
		enum Estado { FILA, LIDA, PRONTA, FALHOU } estado = FILA;
		std::string caminho;
		Modo modo;
		int pedidoW, pedidoH;
		int w = 0, h = 0;
		unsigned int tex = 0;
		unsigned int uso = 0;      // último quadro em que foi pedida
		unsigned int desde = 0;    // instante em que ficou pronta (para surgir aos poucos)
		std::vector<unsigned char> px;
	};

	static std::shared_ptr<Capas>& get();
	~Capas();

	// devolve sempre um objeto; use tex só quando estado == PRONTA
	std::shared_ptr<Capa> pede(const std::string& caminho, Modo modo, int w = 0, int h = 0);

	// uma vez por quadro: envia à GPU o que ficou pronto e descarta o que não é usado há tempo
	void quadro();

	bool unload() override;
	void reload() override {}

private:
	Capas();
	void trabalha();
	static bool le(Capa& c);

	std::map<std::string, std::shared_ptr<Capa>> mCapas; // só a linha principal mexe
	std::list<std::shared_ptr<Capa>> mFila, mLidas;       // protegidas por mMutex
	std::mutex mMutex;
	std::condition_variable mCond;
	std::thread mThread;
	bool mFim = false;
	unsigned int mQuadro = 0;
};

#endif // ES_APP_VIEWS_VITRINE_CAPAS_H
