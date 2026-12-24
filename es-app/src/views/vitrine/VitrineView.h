#pragma once
#ifndef ES_APP_VIEWS_VITRINE_VITRINE_VIEW_H
#define ES_APP_VIEWS_VITRINE_VITRINE_VIEW_H

#include "views/vitrine/Capas.h"
#include "GuiComponent.h"
#include <memory>
#include <string>
#include <vector>

class FileData;
class Font;
class TextCache;

// BTV9: tela inicial da vitrine. O item em foco ocupa a tela inteira; a fileira de baixo tem os apps,
// "Jogos" (abre a grade) e os últimos jogos abertos.
class VitrineView : public GuiComponent
{
public:
	VitrineView(Window* window);

	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void onShow() override;
	void onHide() override;
	std::vector<HelpPrompt> getHelpPrompts() override { return std::vector<HelpPrompt>(); }

private:
	struct Item
	{
		FileData* jogo = nullptr; // nullptr = "Jogos"
		bool app = false;
		std::string chave, imagem, rotulo;
		unsigned int cor = 0x1B1D21FF;
		std::shared_ptr<TextCache> cRotulo, cTitulo, cSub;
	};

	void monta();
	void move(int d);
	void abre();
	bool fundo(const Item& item, float alfa); // false = a imagem ainda está sendo lida

	std::vector<Item> mItens;
	int mCursor;
	Item mFundo, mFundoAntes; // o que está na tela e o que está saindo
	int mTroca;               // ms desde a troca do fundo
	float mAnel;              // posição do contorno do foco, em itens
	int mDir, mRepete;
	std::string mHora;
	std::shared_ptr<TextCache> mCacheHora;
	std::shared_ptr<Font> mFonteTitulo, mFonteSub, mFonteRotulo, mFonteHora;
};

#endif // ES_APP_VIEWS_VITRINE_VITRINE_VIEW_H
