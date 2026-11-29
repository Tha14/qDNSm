#include <stddef.h>
#include <string.h>
#include <sys/prx.h>

#include "NetProbeProtocol.hpp"
#include "TlsFetch.hpp"
#include "UpdateJob.hpp"

SYS_MODULE_INFO(qDNSmNetLib, 0, 1, 1);
SYS_MODULE_START(module_start);
SYS_MODULE_STOP(module_stop);

extern "C" int module_start(size_t args, void* argp)
{
	NetProbeRequest* request = static_cast<NetProbeRequest*>(argp);

	if ((request != nullptr) &&
		(args == sizeof(NetProbeRequest)) &&
		(request->magic == kNetProbeMagic) &&
		(request->version == kNetProbeVersion))
	{
		request->moduleMagic = kNetProbeModuleMagic;
		request->moduleVersion = kNetProbeVersion;
		request->moduleStartSeen = 1;
		request->done = 0;
		request->cancelled = 0;

		if (request->job == kNetProbeJobUpdate)
		{
			RunTlsProbe(*request);

			const int32_t firstStage = request->stage;
			const int32_t firstError = request->error;
			const int32_t firstTlsError = request->tlsError;
			const int32_t firstNetError = request->netError;
			const int32_t firstHttpStatus = request->httpStatus;
			const uint32_t firstBytes = request->bytes;
			char firstOutputPath[sizeof(request->outputPath)];

			strncpy(firstOutputPath, request->outputPath,
				sizeof(firstOutputPath) - 1);
			firstOutputPath[sizeof(firstOutputPath) - 1] = '\0';

			if (!request->cancelled && (request->url2[0] != '\0') &&
				!NetProbeStopRequested(request))
			{
				strncpy(request->url, request->url2, sizeof(request->url) - 1);
				strncpy(request->outputPath, request->outputPath2,
					sizeof(request->outputPath) - 1);
				request->url[sizeof(request->url) - 1] = '\0';
				request->outputPath[sizeof(request->outputPath) - 1] = '\0';

				RunTlsProbe(*request);

				request->stage2 = request->stage;
				request->error2 = request->error;
				request->tlsError2 = request->tlsError;
				request->netError2 = request->netError;
				request->httpStatus2 = request->httpStatus;
				request->bytes2 = request->bytes;
			}

			strncpy(request->outputPath, firstOutputPath,
				sizeof(request->outputPath) - 1);
			request->outputPath[sizeof(request->outputPath) - 1] = '\0';

			request->stage = firstStage;
			request->error = firstError;
			request->tlsError = firstTlsError;
			request->netError = firstNetError;
			request->httpStatus = firstHttpStatus;
			request->bytes = firstBytes;

			ApplyUpdateResult(*request);
		}
		else
		{
			request->stage = kNetProbeStageStart;
			request->error = kNetProbeErrorArgs;
		}

		request->done = 1;
	}

	return 0;
}

extern "C" int module_stop(size_t args, void* argp)
{
	NetProbeRequest* request = static_cast<NetProbeRequest*>(argp);

	if ((request != nullptr) && (request->magic == kNetProbeMagic))
		request->moduleStopSeen = 1;

	return 0;
}
