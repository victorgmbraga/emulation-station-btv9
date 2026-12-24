#pragma once
#ifndef ES_APP_VIEWS_VITRINE_VITRINE_GRID_VIEW_H
#define ES_APP_VIEWS_VITRINE_VITRINE_GRID_VIEW_H

#include "views/gamelist/BasicGameListView.h"
#include <map>

class TextureResource;

// BTV9: grade de jogos da vitrine. Consoles em abas no alto (LB/RB, ou subir até elas) e as telas dos jogos
// embaixo. Herda da lista básica o que não é visual: pastas, favoritos, opções, exclusão e coleções.
class VitrineGridView : public BasicGameListView
{
public:
	VitrineGridView(Window* window, FileData* root);

	static void abreJogos(); // da tela inicial: o último console visto

	void onThemeChanged(const std::shared_ptr<ThemeData>& theme) override;
	void setCursor(FileData* file, bool refreshListCursorPos = false) override;
	bool input(InputConfig* config, Input input) override;
	void update(int deltaTime) override;
	void render(const Transform4x4f& parentTrans) override;
	void onShow() override;
	void onHide() override;
	std::vector<HelpPrompt> getHelpPrompts() override { return std::vector<HelpPrompt>(); }

protected:
	void populateList(const std::vector<FileData*>& files) override;
	void remove(FileData* game, bool deleteFile, bool refreshView = true) override;

private:
	struct Nome { std::shared_ptr<TextCache> normal, foco, dentro; };

	int indice();
	bool move(int dx, int dy);
	void trocaConsole(int d);
	void rola(bool jogado);
	const Nome& nome(int i);

	std::vector<FileData*> mJogos;
	std::map<int, Nome> mNomes;
	float mRolagem;     // linha no alto da tela; anima até mLinha
	int mLinha;
	int mDx, mDy, mRepete, mVezes;
	std::shared_ptr<TextureResource> mCoracao;
	std::shared_ptr<Font> mFonteAba, mFonteNome, mFonteNomeFoco;
	std::vector<std::pair<SystemData*, std::shared_ptr<TextCache>>> mAbas;

	static bool sNasAbas;
	static std::string sUltimo;
};

#endif // ES_APP_VIEWS_VITRINE_VITRINE_GRID_VIEW_H
