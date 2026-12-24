#pragma once
#ifndef ES_APP_VIEWS_VITRINE_VITRINE_H
#define ES_APP_VIEWS_VITRINE_VITRINE_H

#include "renderers/Renderer.h"
#include "resources/Font.h"
#include <memory>
#include <string>
#include <vector>

class FileData;
class SystemData;

// BTV9: interface "vitrine" (parecida com a de uma TV box), desenhada em 1080p de verdade e com letra lisa.
// Liga com a opção Interface=vitrine; com "classica" vale o carrossel em pixel art de sempre.
namespace Vitrine
{
	bool ativa();

	// converte medidas do desenho (feito em 1920x1080) para a tela
	float u(float px);

	enum Peso { MEDIO, SEMI };
	std::shared_ptr<Font> fonte(float px, Peso peso);

	// consoles mostrados nas abas: favoritos (se houver), jogos nativos e os demais na ordem do es_systems.cfg
	std::vector<SystemData*> abas(SystemData* atual = nullptr);
	SystemData* sistemaMidia();          // apps (YouTube, Kodi); nullptr se não existir
	std::string nomeCurto(SystemData* s); // nome do tema minui ("Nintendo" em vez de "Nintendo Entertainment System")

	std::string titulo(FileData* f);     // sem "(USA) (Rev 1)" e com o artigo na frente
	std::string imagem(FileData* f);     // <pasta da ROM>/media/<nome>.png

	// corta o texto com reticências para caber em maxW
	std::string cabe(const std::shared_ptr<Font>& f, const std::string& texto, float maxW);

	// desenho; as coordenadas já são da tela
	unsigned int comAlfa(unsigned int cor, float alfa);
	// retângulo de cantos redondos com borda suavizada; tex = 0 desenha cor lisa
	void cartao(unsigned int tex, float x, float y, float w, float h, float raio, unsigned int cor);
	void contorno(float x, float y, float w, float h, float raio, float espessura, unsigned int cor);
	void texto(const std::shared_ptr<Font>& f, TextCache* c, float x, float y, unsigned int cor);
}

#endif // ES_APP_VIEWS_VITRINE_VITRINE_H
