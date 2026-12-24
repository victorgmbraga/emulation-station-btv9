#include "views/vitrine/Capas.h"

#include "renderers/Renderer.h"
#include "ImageIO.h"
#include <SDL_timer.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <malloc.h>

static const size_t MAX_CAPAS = 28;            // grade: 12 à vista e 8 vizinhas; ~0,5 MB cada na grade
static const unsigned int QUADROS_NA_FILA = 20; // pedido abandonado (rolagem rápida) sai da fila

std::shared_ptr<Capas>& Capas::get()
{
	static std::shared_ptr<Capas> c;
	if(!c)
	{
		c = std::shared_ptr<Capas>(new Capas());
		ResourceManager::getInstance()->addReloadable(c);
	}
	return c;
}

Capas::Capas()
{
	mThread = std::thread(&Capas::trabalha, this);
}

Capas::~Capas()
{
	{
		std::lock_guard<std::mutex> l(mMutex);
		mFim = true;
	}
	mCond.notify_all();
	mThread.join();
}

std::shared_ptr<Capas::Capa> Capas::pede(const std::string& caminho, Modo modo, int w, int h)
{
	const std::string chave = std::to_string(modo) + ":" + std::to_string(w) + "x" + std::to_string(h) + ":" + caminho;
	std::shared_ptr<Capa>& c = mCapas[chave];
	if(!c)
	{
		c = std::make_shared<Capa>();
		c->caminho = caminho;
		c->modo = modo;
		c->pedidoW = w;
		c->pedidoH = h;
		{
			std::lock_guard<std::mutex> l(mMutex);
			mFila.push_back(c);
		}
		mCond.notify_one();
	}
	c->uso = mQuadro;
	return c;
}

void Capas::quadro()
{
	mQuadro++;

	std::shared_ptr<Capa> envia[2];
	{
		std::lock_guard<std::mutex> l(mMutex);
		for(auto& e : envia)
			if(!mLidas.empty())
			{
				e = mLidas.front();
				mLidas.pop_front();
			}
		mFila.remove_if([this](const std::shared_ptr<Capa>& c) { return mQuadro - c->uso > QUADROS_NA_FILA; });
	}
	for(auto& c : envia)
	{
		if(!c || c.use_count() == 1) // esquecida por unload() enquanto era lida
			continue;
		if(c->px.empty())
		{
			c->estado = Capa::FALHOU;
			continue;
		}
		c->tex = Renderer::createTexture(Renderer::Texture::RGBA, true, false, c->w, c->h, c->px.data());
		Renderer::bindTexture(0);
		std::vector<unsigned char>().swap(c->px);
		c->estado = Capa::PRONTA;
		c->desde = SDL_GetTicks();
	}

	for(auto it = mCapas.begin(); it != mCapas.end(); )
	{
		// saiu da fila sem ser lida: esquece, para poder ser pedida de novo
		const Capa& c = *it->second;
		if(c.estado == Capa::FILA && it->second.use_count() == 1)
			it = mCapas.erase(it);
		else
			++it;
	}
	while(mCapas.size() > MAX_CAPAS)
	{
		auto velha = mCapas.end();
		for(auto it = mCapas.begin(); it != mCapas.end(); ++it)
			if(it->second->estado != Capa::FILA && mQuadro - it->second->uso > 1 &&
				(velha == mCapas.end() || it->second->uso < velha->second->uso))
				velha = it;
		if(velha == mCapas.end())
			break;
		if(velha->second->tex)
			Renderer::destroyTexture(velha->second->tex);
		velha->second->tex = 0;
		mCapas.erase(velha);
	}
}

bool Capas::unload()
{
	{
		std::lock_guard<std::mutex> l(mMutex);
		mFila.clear();
		mLidas.clear();
	}
	for(auto& c : mCapas)
		if(c.second->tex)
		{
			Renderer::destroyTexture(c.second->tex);
			c.second->tex = 0;
			c.second->estado = Capa::FALHOU;
		}
	mCapas.clear();
	malloc_trim(0); // o jogo que vai abrir precisa dessa memória
	return true;
}

void Capas::trabalha()
{
	std::unique_lock<std::mutex> l(mMutex);
	while(true)
	{
		mCond.wait(l, [this] { return mFim || !mFila.empty(); });
		if(mFim)
			return;
		std::shared_ptr<Capa> c = mFila.front();
		mFila.pop_front();
		l.unlock();
		if(!le(*c))
			c->px.clear();
		l.lock();
		mLidas.push_back(c);
	}
}

// recorte (sx, sy, sw, sh) da origem -> dw x dh, por média de área, em duas passadas
static std::vector<unsigned char> ajusta(const std::vector<unsigned char>& o, int ow, float sx, float sy, float sw, float sh, int dw, int dh)
{
	struct Peso { int i; float p; };
	auto pesos = [](float inicio, float tam, int destino, int limite) {
		std::vector<std::vector<Peso>> r(destino);
		const float passo = tam / destino;
		for(int d = 0; d < destino; d++)
		{
			const float a = inicio + d * passo, b = a + passo;
			float soma = 0;
			for(int i = std::max(0, (int)floorf(a)); i < std::min(limite, (int)ceilf(b)); i++)
			{
				const float p = std::min(b, i + 1.0f) - std::max(a, (float)i);
				if(p > 0.0005f) { r[d].push_back({ i, p }); soma += p; }
			}
			if(r[d].empty()) { r[d].push_back({ std::max(0, std::min(limite - 1, (int)a)), 1 }); soma = 1; }
			for(auto& p : r[d]) p.p /= soma;
		}
		return r;
	};
	const int oh = (int)(o.size() / 4 / ow);
	const auto px = pesos(sx, sw, dw, ow), py = pesos(sy, sh, dh, oh);

	const int l0 = py.front().front().i, l1 = py.back().back().i;
	std::vector<float> meio((size_t)(l1 - l0 + 1) * dw * 4);
	for(int y = l0; y <= l1; y++)
		for(int x = 0; x < dw; x++)
		{
			float* m = &meio[((size_t)(y - l0) * dw + x) * 4];
			for(const auto& p : px[x])
			{
				const unsigned char* s = &o[((size_t)y * ow + p.i) * 4];
				for(int k = 0; k < 4; k++) m[k] += s[k] * p.p;
			}
		}
	std::vector<unsigned char> r((size_t)dw * dh * 4);
	for(int y = 0; y < dh; y++)
		for(int x = 0; x < dw; x++)
		{
			float s[4] = { 0, 0, 0, 0 };
			for(const auto& p : py[y])
			{
				const float* m = &meio[((size_t)(p.i - l0) * dw + x) * 4];
				for(int k = 0; k < 4; k++) s[k] += m[k] * p.p;
			}
			for(int k = 0; k < 4; k++) r[((size_t)y * dw + x) * 4 + k] = (unsigned char)(s[k] + 0.5f);
		}
	return r;
}

bool Capas::le(Capa& c)
{
	FILE* f = fopen(c.caminho.c_str(), "rb");
	if(!f)
		return false;
	std::vector<unsigned char> dados;
	unsigned char buf[16384];
	size_t n;
	while((n = fread(buf, 1, sizeof(buf), f)) > 0)
		dados.insert(dados.end(), buf, buf + n);
	fclose(f);

	size_t w = 0, h = 0;
	std::vector<unsigned char> img = ImageIO::loadFromMemoryRGBA32(dados.data(), dados.size(), w, h);
	if(img.empty() || !w || !h)
		return false;

	if(c.modo == ORIGINAL)
	{
		c.w = (int)w;
		c.h = (int)h;
		c.px.swap(img);
		return true;
	}

	const float dp = (float)c.pedidoW / c.pedidoH;
	float op = (float)w / h, sx = 0, sy = 0, sw = (float)w, sh = (float)h;
	if(c.modo == CABER)
	{
		const float esc = std::min((float)c.pedidoW / w, (float)c.pedidoH / h);
		c.w = std::max(1, (int)(w * esc + 0.5f));
		c.h = std::max(1, (int)(h * esc + 0.5f));
	}
	else
	{
		c.w = c.pedidoW;
		c.h = c.pedidoH;
		// SNES, Mega Drive, PlayStation...: a TV antiga mostrava tudo em 4:3, seja qual for a resolução
		if(op > 1.13f && op < 1.46f)
			op = 4.0f / 3.0f;
		if(op > dp) { sw = w * dp / op; sx = (w - sw) / 2; }
		else        { sh = h * op / dp; sy = (h - sh) / 2; }
	}
	c.px = ajusta(img, (int)w, sx, sy, sw, sh, c.w, c.h);
	return true;
}
