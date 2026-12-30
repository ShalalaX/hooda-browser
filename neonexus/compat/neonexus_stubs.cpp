#include "html/ksslkeygen.h"

class KSSLKeyGenPrivate {};

KSSLKeyGen::KSSLKeyGen(QWidget *parent) : QWizard(parent), d(nullptr) {}
KSSLKeyGen::~KSSLKeyGen() = default;
QStringList KSSLKeyGen::supportedKeySizes() { return { QStringLiteral("2048") }; }
int KSSLKeyGen::generateCSR(const QString &, const QString &, int, int) { return -1; }
void KSSLKeyGen::setKeySize(int) {}
bool KSSLKeyGen::validateCurrentPage() { return true; }
