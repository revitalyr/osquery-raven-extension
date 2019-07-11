#include "encoders/encoderfactory.h"
#include "pattern.h"
#include "parsetree.h""

#define	NOT_IMPLEMENTED	throw std::runtime_error(__FUNCDNAME__)

EncoderFactory::EncoderFactory() {
	NOT_IMPLEMENTED;
}

std::shared_ptr<Encoder> EncoderFactory::get(const std::string& chain) {
	NOT_IMPLEMENTED;
}

bool parse(const Pattern& p, ParseTree& tree) {
	NOT_IMPLEMENTED;
}
