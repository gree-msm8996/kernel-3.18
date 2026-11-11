#
# Makefile for the msm networking support.
#

obj-$(CONFIG_MSM_RMNET_MHI) += msm_rmnet_mhi.o
obj-$(CONFIG_ECM_IPA) += ecm_ipa.o
obj-$(CONFIG_RNDIS_IPA) += rndis_ipa.o
obj-$(CONFIG_MSM_RMNET_BAM) += msm_rmnet_bam.o

# CAF tracepoint headers define TRACE_INCLUDE_PATH as ".", which makes
# define_trace.h emit #include "./rndis_ipa_trace.h". That resolves relative
# to include/trace/ unless the source directory is on the include path.
ccflags-y += -I$(srctree)/$(src)
